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

## Driver V1.4.1

El driver conserva la decisión de cada alarma en `accionactivar` y
`acciondesactivar`. Si la segunda no contiene EMAIL, el restablecimiento
no genera otro correo. El envío pasa a un hilo independiente de adquisición
y de comandos. Cada entrada EMAIL del directorio conserva sus destinatarios
To y Cc en el mismo mensaje.

### Configuración

Añadir o ajustar estas claves en la sección existente de `configdb.cfg`,
sin duplicarlas. Reiniciar el driver para aplicar los ajustes. Las claves
nuevas son opcionales y exclusivas del driver.

```ini
smtp_servidor=smtps://smtp.gmail.com:465
smtp_from=Automonitor
smtp_usuario=cuenta@example.org
smtp_attempts=0,30,120,300,600
smtp_ttl=900
smtp_connect_timeout=10
smtp_timeout=30
```

Usar el servidor y la cuenta autorizados del sitio. Mantener `smtp_pass`
en el archivo local protegido. Para Gmail utilizar una contraseña de aplicación
cuando la cuenta lo requiera. El driver ya no recurre a credenciales integradas.
Se muestra Automonitor como nombre. Si smtp_from contiene un buzón simple,
se usa para el sobre SMTP, From y Reply-To. Si contiene el nombre del equipo,
se usa smtp_usuario como buzón. To y Cc admiten una dirección simple cada uno.

- `smtps://` activa TLS implícito. `smtp://` requiere STARTTLS, por ejemplo
  en 587. Se comprueban el nombre y la cadena de confianza. Para una autoridad
  privada, `smtp_ca_file` permite indicar un archivo PEM de confianza.
- Los límites están en segundos. La conexión admite 1 a 120 y el intento
  completo 1 a 300. Los valores fuera de rango usan sus predeterminados.
- `smtp_attempts` admite hasta 20 tiempos enteros crecientes desde el evento,
  empezando en 0 y menores de 86400. Usar solo 0 para un único intento.
  Una lista inválida recupera la predeterminada.
- `smtp_ttl` admite 1 a 86400 segundos. No se inicia un intento al vencer la
  ventana. Se omiten tiempos iguales o superiores a ella. El último intento
  predeterminado empieza a los diez minutos si el consumidor está disponible.
  Los quince minutos limitan retrasos de cola. No hay un sexto intento.

### Incidencias y seguimiento

`log/smtp.log` registra contexto, intento, resultado libcurl, respuesta SMTP
y tiempos. Rota de forma independiente al superar 1 MiB. Un 250 final
confirma aceptación del servidor. Verificar la recepción en el buzón.

| Resultado | Comportamiento |
|---|---|
| DNS, conexión, desconexión o timeout antes de transferir el cuerpo | Reintentar según calendario |
| Rechazo explícito 4xx | Reintentar |
| 535, otros 5xx, certificado inválido o configuración inválida | Finalizar y corregir la causa |
| Transferencia iniciada sin confirmación final ni rechazo explícito | Marcar entrega incierta y revisar el buzón antes de repetir |

La cola admite hasta 511 pendientes más un envío en curso. Al saturarse
descarta y registra el nuevo envío. El cierre espera la operación en curso
y descarta pendientes. La cola reside en memoria y no escribe estados en SQL.

La fecha y la medición corresponden al evento original. Si se confirma el
restablecimiento antes de preparar el correo pendiente, la plantilla estándar
añade la línea de estado Restablecida. Una nueva activación tiene su propio
estado. Las plantillas personalizadas deben conservar los marcadores y la
lista HTML de la plantilla distribuida.

## Medición opcional en el correo de alarma

La plantilla estándar omite la viñeta Valor cuando falta la medición. El cero se muestra. Véase [el criterio y sus pruebas](etapas/31_valor_opcional_alarma.md).
