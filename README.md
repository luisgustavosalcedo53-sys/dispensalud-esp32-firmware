# DispenSalud · Firmware ESP32

Programa del pastillero de cuatro compartimentos de **DispenSalud**, con sensores,
pulsadores, luces, LCD, buzzer y comunicación HTTPS con el servidor.

**Versión publicada:** `2.1.3-luis-access-test` · protocolo de intercambio v2.
Corresponde al código cuya prueba manual de acceso confirmó el usuario el
1 de diciembre de 2026. Esta publicación conserva los seis fuentes originales.

## ¿Qué contiene este repositorio?

Los seis archivos forman **un solo firmware**, compilado y cargado en el ESP32.
El archivo `.ino` coordina cinco archivos de apoyo `.h`.
Este repositorio no incluye los proyectos completos de Android, web o backend;
para conectarse necesita un servidor compatible y un equipo registrado.

| Archivo | Para qué sirve |
|---|---|
| `DispenSaludConectado.ino` | Coordina sensores, botones, luces, LCD, buzzer, horarios, Wi-Fi y comunicación con el servidor. |
| `HardwareLog.h` | Conserva eventos de sensores, botones y salidas para transmitirlos y gestionar confirmaciones. |
| `RemoteControl.h` | Aplica órdenes remotas, limita pruebas temporales y da prioridad a los recordatorios. Incluye la prueba manual de acceso. |
| `ServerCA.h` | Contiene certificados raíz **públicos** para verificar el servidor HTTPS. No contiene claves privadas. |
| `StableInput.h` | Filtra cambios breves para obtener lecturas más estables de sensores y pulsadores. |
| `Storage.h` | Gestiona agenda, estados y eventos guardados localmente con LittleFS. |

## Cómo se conecta con la app y la web

```mermaid
flowchart LR
    A[Aplicación Android] --> S[Servidor de DispenSalud]
    W[Página web] --> S
    E[ESP32] -->|Consulta HTTPS: agenda y órdenes| S
    E -->|Envía estados, eventos y confirmaciones| S
    S --> D[(Firestore)]
    S -->|Respuestas y resultados| A
    S -->|Respuestas y resultados| W
```

El ESP32 se conecta al Wi-Fi de 2.4 GHz y consulta periódicamente al servidor.
La app y la web envían acciones a través de su integración con el sistema;
**el ESP32 no se conecta directamente a Firestore en este código**.
El servidor gestiona la persistencia y los permisos correspondientes.

Base configurada: `https://www.dispensalud.site/api/devices/v1/`.
Las rutas del equipo incluyen su ID: `<id>/plan/` y `<id>/exchange/`.
La autenticación del dispositivo usa `Authorization: Bearer <clave_del_equipo>`.
Esta clave se configura localmente; no está incluida en los fuentes.

La disponibilidad del sitio y la compatibilidad del backend dependen del
servidor administrado por el equipo. Publicar este repositorio no despliega
automáticamente una web ni modifica el servidor.

## Componentes y pines

Asignación declarada en esta versión para **ESP32 clásico**. Antes de cargar,
confirmar que el circuito físico coincide y que existe resistencia para cada LED.

| Componente | Casilla 1 | Casilla 2 | Casilla 3 | Casilla 4 |
|---|---:|---:|---:|---:|
| Sensor | GPIO 16 | GPIO 17 | GPIO 18 | GPIO 19 |
| Pulsador | GPIO 15 | GPIO 4 | GPIO 23 | GPIO 5 |
| LED | GPIO 25 | GPIO 26 | GPIO 27 | GPIO 14 |

- Buzzer: GPIO 33.
- LCD I2C 16×2: dirección `0x27`, SDA 21 y SCL 22 en la placa utilizada.
- Lógica GPIO: 3.3 V. No aplicar 5 V directamente a una entrada del ESP32.
- Sensores configurables como activos en LOW/HIGH; valor inicial LOW.
- Este firmware controla avisos y seguimiento de acceso; no acciona un motor.

## Abrir y cargar con Arduino IDE

Configuración utilizada en la compilación registrada:

| Elemento | Versión / selección |
|---|---|
| Placa | DOIT ESP32 DEVKIT V1 |
| Paquete de placas ESP32 de Espressif | 3.3.12 |
| ArduinoJson | 7.4.2 |
| LiquidCrystal I2C | 1.1.2 |
| Monitor Serie | 115200 baudios |

1. Descargar el repositorio como ZIP y extraerlo.
2. Abrir `DispenSaludConectado/DispenSaludConectado.ino`.
3. Mantener los cinco `.h` en esa misma carpeta; aparecerán como pestañas.
4. Instalar las dependencias indicadas y seleccionar placa y puerto.
5. Verificar el cableado, compilar y cargar.

No se distribuyen volcados de memoria, NVS, contraseñas ni binarios de un equipo.
Las bibliotecas Wi-Fi, HTTPS, Preferences y LittleFS proceden del paquete ESP32.

## Configurar el Wi-Fi y vincular el equipo

1. En la plataforma, crear o seleccionar el equipo desde **Mi pastillero** y
   obtener su ID y clave privada mediante una cuenta autorizada.
2. Si no hay configuración, el ESP32 abre su portal local. Para reabrirlo,
   mantener pulsados los botones de las casillas **1 y 4 durante 5 segundos**.
3. Conectarse a la red `DispenSalud-XXXX`; su contraseña se muestra en el LCD.
4. Abrir `http://192.168.4.1` y completar la red Wi-Fi de 2.4 GHz, su contraseña,
   el ID del equipo y su clave privada. ID y clave son datos diferentes.
5. Pulsar **Guardar y conectar** y esperar la confirmación. El portal dispone
   de 15 minutos; al guardar se cierra para intentar la conexión.
6. Volver a la red habitual y comprobar en **Mi pastillero** el estado reciente.

Si se usa la zona Wi-Fi del celular, necesita Internet para comunicarse con el
servidor. Mantener encendidos los datos y la zona Wi-Fi durante la prueba.
Las credenciales se guardan en Preferences/NVS; este código por sí solo no
acredita cifrado de la memoria del dispositivo.

## Probar una luz y el sensor de su casilla

1. Dejar la mano fuera y comprobar que no haya recordatorio activo en esa casilla.
2. Desde la app o la web, enviar **Encender LED** para esa casilla.
3. Cuando encienda, esperar al menos un segundo con el sensor libre.
4. Acercar la mano: después de una lectura estable, la luz se apaga
   aproximadamente un segundo después de la detección.

La prueba exige una zona libre estable de 500 ms antes de una nueva entrada.
El programa configura 200 ms de filtrado para sensores y 40 ms para botones.
La luz también se apaga al vencer la orden temporal; los recordatorios tienen
prioridad. Los eventos de esta prueba se etiquetan `TEST`: no confirman una
toma ni deben descontar inventario en el backend compatible.

Órdenes implementadas: `SET_LED`, `GET_STATUS`, `LED_TEST` y `TEST_MODE`.
La prueba conjunta de luces y el modo de prueba son funciones diferentes.
Esta versión no implementa las órdenes remotas `BUZZER_TEST` ni
`SILENCE_REMINDER` de otras revisiones del proyecto.

## Alcance de la verificación

- Existe un registro previo de compilación para la placa indicada.
- Se registraron pruebas de la política de control y del filtrado de entradas.
- El 1 de diciembre de 2026 se registró una prueba física de encendido remoto,
  detección de mano y apagado; el usuario confirmó el resultado.
- Esa prueba parcial no acredita por sí sola todas las casillas, autonomía de
  batería, todos los cronogramas ni disponibilidad continua del servidor.
- La publicación del 2 de diciembre conserva los fuentes; no constituye una
  nueva prueba física ni una actualización del firmware cargado.

El sensor detecta presencia/acceso: **no demuestra ingestión ni cuenta pastillas**.
Con una agenda vigente y la hora sincronizada puede continuar temporalmente
sin Internet mientras permanezca encendido. No se acredita aquí un reloj RTC
con respaldo para un arranque sin red después de un apagado.

## Más información

- [Diagnóstico de conexión y luces](docs/DIAGNOSTICO.md).
- [Guía breve para explicar el proyecto](docs/EXPLICACION.md).
- `REVISION_PUBLICACION.json`: inventario y hashes de los fuentes publicados.

Repositorio de documentación y respaldo del firmware del proyecto académico
DispenSalud. Conservar los reconocimientos y la autoría del trabajo del equipo.
No se añade una licencia de redistribución sin acuerdo de sus autores.
