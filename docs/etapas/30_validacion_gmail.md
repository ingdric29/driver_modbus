# Etapa 9 — Envío y recepción de MailCheck 1.0.0 en A030

El 17 de diciembre de 2026 se confirmó la entrega de un mensaje de prueba
desde la Raspberry A030 (Debian 13 ARM64) a la bandeja Recibidos en Gmail.
La evidencia procede del registro de terminal y las capturas del destinatario.
Se omiten direcciones y capturas para proteger la privacidad.

- La prueba de autenticación obtuvo SMTP 235 (2.7.0).
- A las 15:10:33 UTC−04:00, MailCheck usó el usuario SMTP como remitente
  alternativo porque smtp_from identificaba al dispositivo.
- En smtp.gmail.com por 465 con TLS implícito y certificado verificado,
  el servidor aceptó DATA con SMTP 250 (2.0.0), libcurl 0 y MailCheck 0.
  Los 1475,04 ms corresponden a la operación SMTP, no al tiempo de entrega.
- Gmail mostró el mensaje en Recibidos a las 15:10, con asunto
  «AutoMonitor MailCheck 1.0.0» y cuerpo «Prueba SMTP de AutoMonitor.».
  Figuró la cuenta remitente sin el nombre del dispositivo. En los detalles
  se observan gmail.com como dominio de envío y firma, y cifrado estándar TLS.

Se cierra la prueba de envío y recepción de MailCheck para esta configuración.
Una entrega no descarta fallos intermitentes. Queda pendiente comprobar el
emisor de alarmas del driver, que utiliza otra lógica de remitente y TLS.
