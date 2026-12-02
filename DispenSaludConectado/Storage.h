#pragma once
#include <Arduino.h>
#include <LittleFS.h>

constexpr uint16_t MAX_PLAN = 192, MAX_LEDGER = 384;
constexpr uint32_t MAX_EVENTS = 4096;
enum EventKind : uint8_t { ALERT = 1, SILENCED = 2, ACCESS = 4, MISSED = 8 };
struct PlanRow {
  char id[65], label[33], person[33];
  int64_t at;
  uint8_t slot;
};
struct LedgerRow { char id[65]; int64_t at; uint8_t flags; };
struct DiskState {
  uint32_t version, sequence, ackCount, journalGeneration;
  uint16_t count, ledgerCount;
  int64_t bornAt, validUntil;
  char digest[65];
  uint16_t stock[4], threshold[4];
  PlanRow plan[MAX_PLAN];
  LedgerRow ledger[MAX_LEDGER];
};
struct EventRecord {
  char occurrenceId[65], bootId[17];
  int64_t scheduledAt, observedAt;
  uint32_t uptime;
  uint8_t kind, slot;
};
struct EventFrame { EventRecord event; uint32_t crc; };
struct StateHeader { uint32_t magic, size, sequence, crc; };
static DiskState disk = {};
static uint32_t logCount = 0;
static bool storageHealthy = false;

static uint32_t crc32(const void *data, size_t size) {
  const uint8_t *p = static_cast<const uint8_t *>(data);
  uint32_t crc = 0xffffffff;
  while (size--) {
    crc ^= *p++;
    for (uint8_t b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xedb88320 & (0u - (crc & 1)));
  }
  return ~crc;
}
static String logPath(uint32_t generation) { return "/events-" + String(generation) + ".bin"; }
static bool saveState() {
  disk.version = 1;
  ++disk.sequence;
  StateHeader h = {0x44535031, sizeof(disk), disk.sequence, crc32(&disk, sizeof(disk))};
  const char *name = disk.sequence % 2 ? "/state-a.bin" : "/state-b.bin";
  File file = LittleFS.open(name, "w");
  if (!file) return storageHealthy = false;
  bool ok = file.write(reinterpret_cast<uint8_t *>(&h), sizeof(h)) == sizeof(h);
  ok &= file.write(reinterpret_cast<uint8_t *>(&disk), sizeof(disk)) == sizeof(disk);
  file.flush();
  file.close();
  return storageHealthy = ok;
}
static bool loadSnapshot(const char *path, DiskState &out) {
  File file = LittleFS.open(path, "r");
  if (!file || file.size() != sizeof(StateHeader) + sizeof(DiskState)) return false;
  StateHeader h;
  if (file.read(reinterpret_cast<uint8_t *>(&h), sizeof(h)) != sizeof(h) ||
      h.magic != 0x44535031 || h.size != sizeof(out)) return false;
  if (file.read(reinterpret_cast<uint8_t *>(&out), sizeof(out)) != sizeof(out)) return false;
  return out.version == 1 && out.sequence == h.sequence &&
    out.count <= MAX_PLAN && out.ledgerCount <= MAX_LEDGER &&
    h.crc == crc32(&out, sizeof(out));
}
static LedgerRow *ledger(const char *id, int64_t at, bool create = false) {
  for (uint16_t i = 0; i < disk.ledgerCount; ++i)
    if (!strcmp(disk.ledger[i].id, id)) return &disk.ledger[i];
  if (!create || disk.ledgerCount >= MAX_LEDGER) return nullptr;
  auto &row = disk.ledger[disk.ledgerCount++];
  memset(&row, 0, sizeof(row));
  strlcpy(row.id, id, sizeof(row.id));
  row.at = at;
  return &row;
}
static bool readEvent(uint32_t index, EventRecord &event) {
  File file = LittleFS.open(logPath(disk.journalGeneration), "r");
  EventFrame frame = {};
  if (!file || !file.seek(index * sizeof(frame)) ||
      file.read(reinterpret_cast<uint8_t *>(&frame), sizeof(frame)) != sizeof(frame)) return false;
  if (crc32(&frame.event, sizeof(frame.event)) != frame.crc) return false;
  event = frame.event;
  return true;
}
static bool loadStorage() {
  // Never format automatically: that would erase pending events.
  if (!LittleFS.begin(false)) return false;
  DiskState *candidate = new (std::nothrow) DiskState;
  if (!candidate) return false;
  bool have = loadSnapshot("/state-a.bin", disk);
  if (loadSnapshot("/state-b.bin", *candidate) && (!have || candidate->sequence > disk.sequence)) {
    disk = *candidate; have = true;
  }
  delete candidate;
  if (!have) {
    // Existing but corrupt snapshots require recovery, not a silent reset.
    if (LittleFS.exists("/state-a.bin") || LittleFS.exists("/state-b.bin")) return false;
    memset(&disk, 0, sizeof(disk));
    if (!saveState()) return false;
  }
  File file = LittleFS.open(logPath(disk.journalGeneration), "r");
  const size_t bytes = file ? file.size() : 0;
  file.close();
  logCount = bytes / sizeof(EventFrame);
  if (logCount > MAX_EVENTS || disk.ackCount > logCount) return false;
  uint32_t valid = 0;
  for (; valid < logCount; ++valid) {
    EventRecord event;
    if (!readEvent(valid, event)) break;
    if (valid >= disk.ackCount) {
      auto *row = ledger(event.occurrenceId, event.scheduledAt, true);
      if (!row) return false;
      row->flags |= event.kind;
    }
  }
  if (valid != logCount || bytes % sizeof(EventFrame)) {
    // Recover a torn final append by copying only complete CRC-checked frames.
    // Corruption in the middle is not discarded.
    if (valid + 1 < logCount) return false;
    const String path = logPath(disk.journalGeneration);
    File source = LittleFS.open(path, "r"), target = LittleFS.open("/repair.tmp", "w");
    if (!target) return false;
    uint8_t block[512]; size_t remaining = valid * sizeof(EventFrame);
    while (remaining) {
      size_t n = source.read(block, min(remaining, sizeof(block)));
      if (!n || target.write(block, n) != n) return false;
      remaining -= n;
    }
    target.flush(); target.close(); source.close();
    if (!LittleFS.rename("/repair.tmp", path)) return false;
    logCount = valid;
    if (disk.ackCount > logCount) return false;
  }
  return saveState();
}
static bool appendEvent(const EventRecord &event) {
  if (!storageHealthy || logCount >= MAX_EVENTS) return storageHealthy = false;
  EventFrame frame = {};
  frame.event = event; frame.crc = crc32(&frame.event, sizeof(frame.event));
  File file = LittleFS.open(logPath(disk.journalGeneration), "a");
  if (!file) return storageHealthy = false;
  const bool ok = file.write(reinterpret_cast<uint8_t *>(&frame), sizeof(frame)) == sizeof(frame);
  file.flush(); file.close();
  if (!ok) return storageHealthy = false;
  ++logCount;
  return true;
}
static bool compactAcknowledged() {
  if (disk.ackCount != logCount || logCount < 128) return true;
  const uint32_t previous = disk.journalGeneration;
  const String path = logPath(previous + 1);
  File next = LittleFS.open(path, "w");
  if (!next) return false;
  next.close();
  disk.journalGeneration++; disk.ackCount = 0;
  if (!saveState()) return false;
  // Both snapshots must refer to the new journal before the old one is removed.
  if (!saveState()) return false;
  logCount = 0;
  LittleFS.remove(logPath(previous));
  return true;
}
