# Correo de alarmas

Una alarma activa y una notificación entregada son estados diferentes.
Los errores cURL 28 (timeout) y 35 (negociación TLS) indican que el intento
falló; por sí solos no identifican una contraseña incorrecta ni una entrega
en spam. Comprobar primero la conexión y el modo TLS desde la Raspberry.

## MailCheck 1.0.0

Consulte el [manual completo de MailCheck](mailcheck.md) para instalar la
herramienta, utilizar el menú, probar Gmail y analizar los informes.

Ejecutar desde la instalación con el driver activo o detenido. Sin argumentos
abre el menú. Para automatización usar una operación explícita.

```bash
./bin/automonitor-mailcheck --check --ports 465,587 --repeat 3 --interval 5 --export
./bin/automonitor-mailcheck --config /ruta/configdb.cfg --show-config
./bin/automonitor-mailcheck --server smtps://smtp.example.invalid:465 --check
./bin/automonitor-mailcheck --server smtp://smtp.example.invalid:587 --check
./bin/automonitor-mailcheck --auth --ask-pass
./bin/automonitor-mailcheck --full --ask-pass --export informe.json --format json
```

El ejecutable busca configdb.cfg junto a bin/ y nunca lo modifica.
Lee smtp_servidor, smtp_usuario, smtp_pass y smtp_from de la última sección
en orden alfabético. --manual omite el archivo. --server sin --config usa
solo los valores explícitos. Cambiar host, puerto, seguridad o usuario
descarta la clave guardada. --ask-pass necesita una terminal. Nunca pase
contraseñas en la URL ni en argumentos. --user y --from pueden ser visibles
en la lista de procesos. El menú permite introducirlos en privado.

--check ejecuta DNS, TCP, TLS y saludo sin autenticación. --ports prueba
hasta cinco puertos en paralelo (465 TLS implícito, resto STARTTLS).
--repeat (1 a 100) y --interval (1 a 3600 segundos entre rondas, por defecto 1)
solo se aplican a conectividad. --timeout limita cada intento a 1..30 segundos
(6 por defecto). --verbose muestra tiempos acumulados y capacidades conocidas.
--port y --security permiten elegir tls, starttls o none. Este último
solo para redes controladas sin credenciales. Use URL smtp:// para STARTTLS
o smtps:// para TLS implícito. Un nombre sin esquema usa TLS/465 por defecto.

--auth y --full comprueban también AUTH (235) sin enviar. --full incluye
el detalle de conexión automáticamente. Solo --send --to dirección transmite
el mensaje de prueba. MailCheck prioriza --from y luego smtp_from. Si el campo del INI
falta o no es una dirección simple, intenta usar el correo del usuario SMTP.
El driver conserva su propia lógica. Sin usuario ni clave
el modo de envío sirve para relés autorizados sin autenticación. La respuesta
250 al final de DATA acredita aceptación. Verifique la recepción por separado.
No incluye OAuth. El driver conserva su propia política TLS.

--export sin operación ejecuta --check. Admite nombre simple con extensión
.md o .json y --format md|json. Usa log/ junto a bin/, sin sobrescribir.
Revise nombres de equipo y servidor antes de compartir el informe.
El menú exporta el último resultado sin repetir la operación.

Códigos de salida del modo directo

| Código | Significado |
|---|---|
|0|Éxito|
|1, 2, 3|Interno, argumentos, configuración|
|4, 5, 6|DNS, conexión/protocolo, TLS|
|7, 8, 9, 10|Autenticación, remitente, destinatario, datos|
|11, 12, 13|Timeout, exportación, resultados mixtos|

| Resultado | Revisar |
|---|---|
| DNS | Nombre del servidor y resolvedor de la Raspberry |
| Conexión rechazada / timeout | Puerto, firewall/ruta, servicio y posible bloqueo de IP |
| Negociación TLS | Concordancia entre puerto y TLS implícito/STARTTLS |
| Certificado no válido | Nombre del servidor, fecha del sistema, cadena y CA instaladas |
| TLS correcto | Credenciales, remitente autorizado y respuesta final del envío |

Un TLS correcto confirma acceso al servidor, no autenticación ni entrega en
la bandeja de entrada. Solo cambiar `smtp_servidor` por una opción compatible
con las instrucciones del proveedor. La configuración SMTP se carga al iniciar
el driver: modificarla requiere un reinicio controlado de esa instancia.

## Rutina de envío original restaurada

Se toma directamente la rutina `enviar_email` del commit inicial `0c80b7f`,
incluida la construcción del mensaje y las opciones SMTP de libcurl:

```ini
smtp_servidor=smtps://p3plzcpnl463001.prod.phx3.secureserver.net
```

La URL SMTPS sin puerto usa el 465 de libcurl, como antes. Se revierte la
sustitución por STARTTLS/587 del commit `f6f22ae` en la configuración versionada.
La prueba anterior por 587 confirmó TLS, pero los registros posteriores
mostraron `codigo=67 smtp=535 etapa=AUTH`: no confirmó autenticación ni entrega.

El emisor deja de establecer CONNECTTIMEOUT y TIMEOUT. Se retiran del cargador
las opciones `smtp_timeout_conexion` y `smtp_timeout_total` añadidas durante
el diagnóstico; si permanecen en un archivo local, se ignoran. Se conservan
los tiempos predeterminados de libcurl (conexión predeterminada de la biblioteca
y sin límite total añadido por la aplicación). Una operación de correo en
curso puede prolongar el cierre del proceso, como en el emisor original.

Se restablece también la política TLS heredada: con la configuración original
no se verifica la cadena del certificado (`SSL_VERIFYPEER=0`), pero continúa
la comprobación del nombre (`SSL_VERIFYHOST=2`). SMTPS sigue cifrando la conexión.
Se retiran `smtp_ca_file` y la imposición de STARTTLS añadidos durante los
intentos de reparación. El emisor vuelve a utilizar la URL tal como la usaba
el original. La configuración restaurada usa SMTPS para cifrar el envío.

Se restaura la lectura de los cuatro campos SMTP y sus valores por defecto
del cargador original. Los valores presentes en configdb.cfg se mantienen,
al igual que todos los campos de base de datos.
Se mantienen los resultados de error correctos, el buffer de subida seguro,
los logs por alarma y la aceptación por el servidor como condición de éxito.
La traza SMTP verbosa permanece desactivada para no volcar autenticación ni
cuerpos de mensajes en la consola del driver.

## Actualización y comprobación

```bash
cd ~/driver_modbus
git pull --ff-only origin automonitor-modbus-driver-V1.2.0-pruebas
make -j2
```

Comprobar la URL SMTP de la configuración local si se editó manualmente.
Detener la instancia existente con SIGINT/SIGTERM y arrancar una sola instancia
actualizada desde `bin`. No ejecutar el binario nuevo encima del existente.

El log mantiene alarma, dispositivo, directorio, resultado cURL/SMTP y tiempos.
El modo `EMISOR_ORIGINAL limites=libcurl_original` identifica esta restauración.
`INFO: SMTP: ... aceptado por el servidor` confirma la aceptación del mensaje;
no garantiza su llegada a la bandeja de entrada. Si persiste `smtp=535`, el
servidor está rechazando AUTH y la restauración no permite afirmar que el
correo quedó resuelto. No publicar contraseñas para comprobar ese resultado.

## Equivalencia con el original

Se restauran la fecha y las cabeceras originales, el formato multipart/related,
la plantilla y sus sustituciones, Cc y la declaración de contenido del emisor
inicial. Las diferencias que se conservan son el callback acotado al buffer,
el resultado de error si falla la inicialización de cURL y el registro compacto
de los resultados sin activar trazas de autenticación ni volcados del cuerpo.

La prueba compila tanto el emisor actual como una copia sin modificaciones de
`0c80b7f:src/enviarmail.cpp`, guardada en `tests/fixtures/original_enviarmail.cpp`.
Ambos envían a un servidor TLS de loopback con credenciales ficticias y una
fecha fija. Se comparan la autenticación SASL, MAIL FROM, RCPT TO y los bytes
del mensaje completo, con y sin Cc. Solo se normaliza Message-ID, que es único
en cada envío. El resultado de ambas versiones debe coincidir exactamente.
También se prueban una descripción de 120 kB con ASan/UBSan, una negociación
TLS lenta, AUTH rechazado y rechazo tras DATA. Ningún correo sale a Internet.
La aceptación real en la Raspberry sigue necesitando el resultado del servidor.

## Medición opcional en el correo de alarma

La plantilla estándar omite la viñeta Valor cuando falta la medición. El cero se muestra. Véase [el criterio y sus pruebas](etapas/31_valor_opcional_alarma.md).
