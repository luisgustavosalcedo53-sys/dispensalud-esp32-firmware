# Explicación para la exposición

> El ESP32 es el controlador del pastillero. Lee los sensores y botones,
> muestra información en la pantalla y activa luces y sonido. Se comunica
> por Wi-Fi y HTTPS con el servidor de DispenSalud, que recibe los eventos y
> entrega los horarios y las órdenes creadas desde la app o la web.

## ¿Por qué hay seis pestañas en Arduino?

No son seis aplicaciones distintas. El archivo principal coordina el conjunto.
Los otros cinco separan responsabilidades: registrar eventos, atender órdenes,
verificar el servidor, estabilizar lecturas y conservar información local.

## Ejemplo práctico

El cuidador enciende una luz desde la plataforma. El ESP32 consulta la orden,
la ejecuta e informa el resultado. En la prueba manual, la persona aproxima
la mano al sensor y la luz se apaga después de detectar ese nuevo acceso.
Esta prueba no registra que una pastilla haya sido ingerida.

## Qué no incluye este repositorio

No incluye la aplicación Android, la web ni el backend completos. Tampoco
incluye credenciales reales de Wi-Fi, cuentas, equipos o Firebase. Los
certificados de ServerCA.h son certificados públicos de confianza HTTPS.
