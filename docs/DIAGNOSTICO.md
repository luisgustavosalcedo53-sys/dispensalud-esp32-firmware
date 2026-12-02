# Diagnóstico básico

| Síntoma | Qué revisar |
|---|---|
| No conecta al Wi-Fi | Red de 2.4 GHz, alcance, nombre y contraseña; si es un celular, mantener la zona Wi-Fi activa. |
| Wi-Fi conectado pero equipo sin comunicación reciente | Internet del router/celular, hora, verificación HTTPS, ID y clave del equipo, disponibilidad del servidor. |
| «Agenda no vigente» | Actualizar y publicar una agenda válida desde la plataforma; Wi-Fi por sí solo no garantiza que haya horarios recibidos. |
| HTTP 401/403 | Vinculación y credencial del equipo; no publicar la clave en capturas ni incidencias. |
| Orden confirmada pero LED físico apagado | Verificar estado reportado, prioridad del recordatorio, vencimiento y coincidencia de GPIO/casilla; la confirmación lógica no prueba el cableado. |
| Sensor siempre detecta | Comprobar polaridad LOW/HIGH y ajustar el módulo con la casilla despejada; revisar alimentación y montaje. |
| La luz no se apaga al acercar la mano | Usar SET_LED de una casilla, dejar libre el sensor antes, esperar y hacer una nueva entrada; comprobar que el firmware y el backend sean compatibles. |
| No abre el portal local | Conectarse a la red DispenSalud y abrir http://192.168.4.1; reabrir con botones 1 y 4 durante 5 segundos. |

El Monitor Serie usa 115200 baudios. Los mensajes de red, HTTP y órdenes ayudan
a distinguir conexión al router, acceso al servidor y ejecución de una orden.
No borrar NVS/LittleFS como primer paso: contienen configuración e historial.
No modificar el circuito mientras esté energizado.
