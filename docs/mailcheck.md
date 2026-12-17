# AutoMonitor MailCheck 1.0.0

Guía de operación para Linux y Raspberry Pi. MailCheck permite averiguar si
falla la conexión, la autenticación o la aceptación de un correo. Es independiente
del [driver de alarmas](correo.md). Puede ejecutarse con el driver activo.
No inicia adquisición, no accede a la base de datos ni escribe en `configdb.cfg`.

[Instalación](#instalación) · [Menú](#menú) · [Gmail](#gmail) · [Argumentos](#argumentos) · [Informes](#informes) · [Diagnóstico](#diagnóstico)

## Inicio rápido

Desde la carpeta **que contiene** `bin/`, compruebe la versión y el servidor
antes de usar una credencial.

```bash
./bin/automonitor-mailcheck --version
./bin/automonitor-mailcheck --show-config
./bin/automonitor-mailcheck --check --verbose
```

El último comando abre una conexión al servidor configurado. Comprueba el
saludo y las capacidades SMTP sin iniciar sesión ni enviar mensajes. Verifica
TLS salvo si se selecciona expresamente `none`. Para probar otro servidor sin
leer el archivo predeterminado, use `--server`. Para trabajar paso a paso,
ejecute `./bin/automonitor-mailcheck`.

## Instalación

Se necesita un compilador C++11, Make y libcurl con SMTP, SMTPS y TLS.
En Debian o Raspberry Pi OS, si faltan las dependencias de compilación:

```bash
sudo apt-get update &&
sudo apt-get install build-essential git libcurl4-openssl-dev ca-certificates
```

Desde una copia limpia de la rama, compile solo MailCheck en el equipo de
destino. Si hay cambios locales, protéjalos antes de actualizar.

```bash
git status --short --branch
```

```bash
git switch automonitor-driver-V1.4.0 &&
git pull --ff-only origin automonitor-driver-V1.4.0 &&
git log -1 --oneline &&
make bin/automonitor-mailcheck &&
file bin/automonitor-mailcheck &&
./bin/automonitor-mailcheck --version
```

Se espera un ejecutable ELF de la arquitectura local y la salida `MailCheck 1.0.0`
con versiones de libcurl y TLS. `automonitorctl` sigue siendo Python.
Si Git informa de historiales divergentes, deténgase. Conserve el directorio
anterior y, en una ruta nueva, ejecute lo siguiente.

```bash
git clone --branch automonitor-driver-V1.4.0 --single-branch \
  https://github.com/ingdric29/driver_modbus.git "$HOME/driver_modbus_mailcheck" &&
cd "$HOME/driver_modbus_mailcheck" &&
make bin/automonitor-mailcheck &&
./bin/automonitor-mailcheck --version
```

Para reconstruir aunque ya exista un archivo anterior, use
`make -B bin/automonitor-mailcheck`. Para ejecutar las pruebas aisladas,
con Python 3 y OpenSSL instalados, use `python3 tests/test_mailcheck.py`.
La instalación completa con `bash install.sh --skip-packages` presupone
también las dependencias del driver e incluye la herramienta en `dist/`.

### Copia a la instalación principal

No copie un ELF de Cloud x86_64 a la Raspberry ARM64. El ejemplo supone que
se compiló en la propia Raspberry y que la instalación ya tiene `bin/`.
Desde la raíz de la copia compilada, revise `ldd bin/automonitor-mailcheck`.
Resuelva cualquier `not found` antes de continuar. Confirme la ruta y que el
usuario de operación puede acceder al archivo de configuración y a `log/`.

```bash
(
  set -e
  destino="$HOME/automonitor/apps/devlog.d/bin/automonitor-mailcheck"
  test -d "$(dirname "$destino")"
  if test -e "$destino"; then
    respaldo=$(mktemp "$destino.bak.XXXXXX")
    cp -p "$destino" "$respaldo"
    printf 'Respaldo en %s\n' "$respaldo"
  fi
  temporal=$(mktemp "$destino.nuevo.XXXXXX")
  install -m 755 bin/automonitor-mailcheck "$temporal"
  "$temporal" --version
  mv -T "$temporal" "$destino"
  "$destino" --show-config
)
```

Para volver al anterior, cierre MailCheck e instale el respaldo indicado con
`install -m 755 RUTA_DEL_RESPALDO "$HOME/automonitor/apps/devlog.d/bin/automonitor-mailcheck"`.
La sustitución afecta solo a esta herramienta. No requiere reiniciar el driver.

## Ayuda

La ayuda se incluye en el ejecutable y funciona sin conexión ni archivo INI.
Desde la raíz de la instalación:

```bash
./bin/automonitor-mailcheck --help
./bin/automonitor-mailcheck --help all
./bin/automonitor-mailcheck --help errors
```

La guía rápida resume las operaciones. El manual completo incluye todos
los temas. En línea de comandos se imprime sin pausas. Para leerlo por
páginas en Linux puede usar `./bin/automonitor-mailcheck --help all | less`.
Una categoría desconocida devuelve el código 2.

En el menú principal pulsa **H** o **h** y Enter. Elige el número o escribe
el nombre en inglés. Las explicaciones aparecen en español.

| Tecla | Tema de `--help` | Contenido |
|---|---|---|
| 1 | `config` | Archivo, menú, servidor, puerto y modo TLS |
| 2 | `auth` | Credenciales y validación sin envío |
| 3 | `send` | Remitente, destinatario y envío real |
| 4 | `network` | Puertos, rondas, intervalos y tiempos |
| 5 | `export` | Informes Markdown y JSON |
| 6 | `examples` | Ejemplos de uso |
| 7 | `errors` | Salidas de MailCheck, libcurl, SMTP y códigos extendidos |
| 8 | `security` | Protección de credenciales y TLS |
| 9 | `all` | Manual completo |

En temas largos pulsa Enter para avanzar o 0 para abandonar la lectura.
Al finalizar, Enter regresa al índice. Desde el índice, 0 o Enter vuelve
al menú principal. La ayuda conserva la configuración temporal y el último
resultado. Por ejemplo, tras un rechazo SMTP 535, consulta **H → 7**,
vuelve al menú principal y pulsa **8** para revisar el intento sin autenticar
otra vez. El catálogo es orientativo y no altera la clasificación del motor.

## Menú

Sin argumentos se abre el menú. También se puede elegir el archivo de otra
instalación. Ajuste la ruta antes de ejecutar.

```bash
./bin/automonitor-mailcheck --menu --config "$HOME/automonitor/apps/devlog.d/configdb.cfg"
```

| Tecla | Qué hace |
|---|---|
| 1 | Muestra servidor, puerto, seguridad y si existen usuario, contraseña y remitente. Oculta sus valores. |
| 2 | Edita servidor, puerto, seguridad, usuario, remitente y clave temporal. Enter conserva el valor actual de cada campo. Escriba `-` en usuario para quitar la autenticación. |
| 3 | Comprueba el servidor activo sin autenticar. |
| 4 | Pide puertos separados por comas, por ejemplo `465,587`. Los comprueba en paralelo sin credenciales. |
| 5 | Intenta autenticar. No crea un correo. |
| 6 | Solicita un destinatario. Solo `s` confirma el envío real de un mensaje de prueba. |
| 7 | Ejecuta la conexión y autenticación con detalle de tiempos y capacidades. No envía. |
| 8 | Muestra el último diagnóstico con detalle, sin repetirlo. |
| 9 | Guarda el último resultado en `md` o `json`. Enter elige Markdown. |
| H | Abre el [índice de ayuda](#ayuda). |
| 0 | Sale y descarta los cambios temporales. |

Tras una operación, pulse Enter para volver a dibujar el menú o escriba otra
opción. `NO_COLOR=1 ./bin/automonitor-mailcheck --menu` desactiva los colores.
Si modifica los parámetros, ejecute una prueba nueva antes de exportar.
Las opciones 8 y 9 conservan el último resultado aunque cambie el servidor.

## Configuración y credenciales

La raíz se calcula desde el ejecutable real, un nivel por encima de `bin/`.
El archivo predeterminado es `<raíz>/configdb.cfg`. Se utiliza la última
sección en orden alfabético que devuelve el lector INI. Compruebe la opción 1
si hay varias secciones. Sin configuración válida, el menú predeterminado
permite usar la opción 2. Una ruta explícita inválida produce un error.

| Campo INI | Uso |
|---|---|
| `smtp_servidor` | URL `smtps://host:465` para TLS implícito o `smtp://host:587` para STARTTLS. Sin puerto, los valores son 465 y 25 respectivamente. |
| `smtp_usuario` | Identidad de acceso. En Gmail, correo completo. |
| `smtp_pass` | Clave almacenada. Se puede sustituir temporalmente con `--ask-pass`. |
| `smtp_from` | Remitente preferido si contiene un correo simple. Puede ser un alias autorizado. |

`--server` por sí solo omite el archivo predeterminado. Con `--config` explícito
se carga ese archivo primero. Cambiar host, puerto, seguridad o usuario descarta
la contraseña anterior. Al autenticar con usuario y sin clave, MailCheck
solicita una por terminal. La entrada de la contraseña se oculta. Otros campos
pueden quedar visibles en pantalla o en la lista de procesos.

Nunca incluya claves en la URL, argumentos, capturas o informes de soporte.
Restrinja el acceso a la configuración al usuario del servicio. Revoque
credenciales expuestas. No se admite OAuth 2.0. La validación TLS utiliza
las autoridades de confianza del sistema o el archivo PEM indicado mediante
`SSL_CERT_FILE`. Use únicamente certificados de confianza.

### Selección del remitente

En la opción 6 y en `--send`, MailCheck utiliza, en este orden:

1. El remitente explícito de `--from` o de la opción 2. Si es inválido,
   se devuelve el código 3 para evitar enviar con una identidad inesperada.
2. La dirección en `smtp_from`, si cumple el formato simple de MailCheck.
3. El usuario SMTP activo si es un correo válido. Así, cuando
   `smtp_from=Automonitor-A030`, se utiliza el correo de `smtp_usuario`.

La opción 1 y `--show-config` indican «Usuario SMTP (alternativo)» cuando
corresponde. Al enviar aparece un aviso. Se usa la dirección en el sobre
SMTP y en la cabecera From. No se incluye el nombre del dispositivo en
el mensaje ni se modifica el INI. Si no hay un correo utilizable, el envío
se detiene con código 3 antes de conectar. La validación es de formato.
El servidor decide si autoriza el remitente. Esta regla solo se aplica
a MailCheck. El emisor de alarmas del driver usa su configuración original.

## Gmail

1. **Compruebe la red desde el equipo afectado.** Este ejemplo compara
   dos puertos durante diez rondas, sin leer la cuenta configurada.

```bash
./bin/automonitor-mailcheck --check --server smtp.gmail.com \
  --ports 465,587 --repeat 10 --interval 5 --timeout 10 --verbose --export
```

2. **Prepare la cuenta.** Active la [verificación en dos pasos](https://myaccount.google.com/signinoptions/two-step-verification)
   y genere una [contraseña de aplicación](https://myaccount.google.com/apppasswords)
   específica para el equipo. Algunas políticas de Google impiden generarla.
   Consulte la [ayuda de Google](https://support.google.com/accounts/answer/185833?hl=es).
3. **Pruebe AUTH.** Sustituya las direcciones de ejemplo. Introduzca los 16
   caracteres sin espacios de agrupación cuando se solicite la clave. Confirme
   el host antes de introducirla. No use la clave de Gmail en otro proveedor.

```bash
./bin/automonitor-mailcheck --auth --server smtps://smtp.gmail.com:465 \
  --user cuenta@gmail.com --ask-pass
```

4. **Solo si desea enviar un mensaje real**, después del 235, use un buzón
   controlado. En línea de comandos `--send` no pide confirmación adicional.

```bash
./bin/automonitor-mailcheck --send --server smtps://smtp.gmail.com:465 \
  --user cuenta@gmail.com --ask-pass --from cuenta@gmail.com --to cuenta@gmail.com
```

Para 587 cambie la URL a `smtp://smtp.gmail.com:587`. Un 250 tras DATA con
libcurl 0 confirma aceptación por el servidor. Verifique aparte la recepción,
incluido spam. El éxito de MailCheck no actualiza el driver ni valida el flujo
de alarmas de producción.

## Argumentos

Use una sola operación por ejecución. Separe cada opción de su valor con un
espacio. Con opciones de conexión y sin operación se ejecuta `--check`.
Para automatizar, indique la operación explícitamente.

| Opción | Comportamiento |
|---|---|
| `--help`, `--version` | Muestran ayuda o identificación y terminan. Se admite `--help TEMA`. |
| `--menu`, `--show-config` | Abren el menú o imprimen la configuración protegida. |
| `--check`, `--auth`, `--full` | Conexión, autenticación o autenticación detallada. Ninguna envía. |
| `--send` | Transmite un mensaje fijo. Requiere remitente y `--to`. Sin usuario ni clave admite relés autorizados. |
| `--config RUTA`, `--manual` | Archivo explícito o sesión sin archivo. Son excluyentes. `--manual` solo abre el menú. |
| `--server HOST` | Nombre, IPv4, IPv6 entre corchetes o URL SMTP sin usuario, ruta ni parámetros. Un host nuevo sin esquema parte de TLS/465. |
| `--port N`, `--security MODO` | Puerto 1–65535 y modo `tls`, `starttls` o `none`. El modo sin cifrado impide autenticar. Limítelo a redes controladas. |
| `--user CUENTA`, `--ask-pass` | Usuario y solicitud de clave por terminal. Esta última requiere usuario y una operación autenticada. |
| `--from DIRECCIÓN`, `--to DIRECCIÓN` | Una dirección simple por campo, sin nombre visible ni lista. `--to` solo con `--send`. |
| `--timeout N` | Límite por intento en segundos, 1–30, predeterminado 6. |
| `--ports LISTA` | De uno a cinco puertos distintos. 465 usa TLS implícito y el resto STARTTLS. Incompatible con `--port` y `--security`. |
| `--repeat N`, `--interval N` | De 1 a 100 rondas y de 1 a 3600 segundos de pausa entre rondas. Ambos valen 1 por defecto. `--interval` requiere `--repeat`. |
| `--verbose` | Amplía el resumen con comprobaciones, posibles causas, respuesta protegida, tiempos, capacidades EHLO y sistema. |
| `--export [NOMBRE]`, `--format md\|json` | Genera un informe de la operación. El formato requiere exportación. |

`--ports`, `--repeat` y `--interval` son exclusivos de conectividad.
Para TLS implícito en un puerto alternativo use `--port 8465 --security tls`
en lugar de `--ports`.

## Informes

```bash
./bin/automonitor-mailcheck --export
./bin/automonitor-mailcheck --check --export --format json
./bin/automonitor-mailcheck --check --export revision_smtp.md
```

Cada comando anterior hace una prueba nueva. En el menú, exporte el mismo
resultado dos veces con la opción 9 si necesita ambos formatos.
Los archivos se crean en `<raíz>/log/` incluso con `--config` externo.
El nombre automático sigue `mailcheck_AAAAMMDD_HHMMSS_PID.md` o `.json`.
Use nombres simples, únicos y con extensión coincidente. No se admiten rutas,
archivos existentes ni un directorio `log/` que sea enlace simbólico.
Los permisos de creación son 0600. Revise los nombres de equipo y servidor
antes de compartir el archivo.

El JSON identifica versión, fecha con zona, equipo, arquitectura, sistema,
libcurl, TLS, servidor y modo. En `intentos`, cada fila incluye puerto, seguridad,
etapa, código de MailCheck, `curl`, `smtp`, capacidades, detalle y tiempos.
`dns_ms`, `tcp_ms` y `tls_ms` se miden desde el inicio según libcurl.
No los sume. Cero puede indicar que no se alcanzó esa fase.
`total_ms` es la duración del intento. `resultado` resume los códigos.
`exitos`, `fallos` y `porcentaje` agrupan todos los puertos y rondas.
`min_ms`, `media_ms` y `max_ms` consideran solo éxitos. Si no hubo ninguno,
los tres son cero. Revise cada puerto por separado para detectar fallos parciales.

## Diagnóstico

La pantalla comienza por el tipo de resultado. Ejemplo de la prueba de
autenticación en el puerto 465, con la duración observada en la A030:

```text
[ ERROR ] Autenticación rechazada
El servidor SMTP rechazó las credenciales presentadas.

smtp.gmail.com  |  465  |  TLS implícito  |  407.54 ms
Recomendación: Verifique el usuario, la contraseña y los permisos SMTP.

Etapa AUTH  |  codigo=7  curl=67  smtp=535
```

Un 535 no distingue una clave incorrecta de una política de acceso.
Sin confirmación 235 ni rechazo explícito se indica «Autenticación sin
confirmar». Una respuesta 454 indica un problema temporal. Ninguno de
estos diagnósticos exige identificar la marca del proveedor.

- En la terminal use `--verbose` con la operación que va a ejecutar.
  `--full` y la opción 7 siempre ofrecen detalle e intentan autenticar.
- Para consultar sin otra conexión, pulse 8 en la misma sesión. La opción
  9 exporta el resultado ampliado aunque se haya mostrado un resumen.
- Las marcas OK y ERROR describen evidencias registradas. OMITIDO indica
  un paso no solicitado, no alcanzado o sin confirmación suficiente.
- La pantalla omite la latencia mínima, media y máxima con menos de dos
  éxitos. Los campos numéricos del JSON se mantienen por compatibilidad.
- Cada intento JSON añade `tipo`, `descripcion`, `posibles_causas`,
  `recomendacion`, `codigo_extendido` y `respuesta_smtp`. Los campos son
  cadenas. El código extendido se toma de la respuesta cuando está presente
  y coincide con la clase SMTP. Por ejemplo, 5.1.1 durante RCPT identifica
  un buzón inexistente. No se deduce un código extendido a partir del 535.
- Solo se conservan frases originales completas reconocidas como seguras.
  Se omiten textos libres, desafíos de autenticación y respuestas con datos
  adicionales. Una frase omitida produce una cadena vacía en el JSON.
  El diagnóstico sigue disponible aunque falte el texto del servidor.

Consulte `echo $?` inmediatamente después del comando. El menú devuelve 0 al
salir normalmente, aunque una prueba haya fallado. Para scripts use modo directo.

| Salida | Interpretación y acción |
|---|---|
| 0 | Operación completada. Interprete el resultado según la operación solicitada. |
| 1 | Error interno. Registre versión y entorno. |
| 2 | Argumentos inválidos. Revise `--help`, rangos y combinaciones. |
| 3 | Configuración inválida. Revise ruta, URL, cuenta, direcciones y terminal para la clave. |
| 4 | Fallo DNS. Compruebe nombre y resolución local. |
| 5 | Fallo de conexión o protocolo. Revise ruta, puerto y saludo. |
| 6 | Error TLS. Revise hora, CA, nombre del certificado y modo de conexión. |
| 7 | AUTH falló o no se confirmó. Con libcurl 67 y SMTP 535 revise cuenta, método y clave. |
| 8 | Remitente rechazado. Revise `smtp_from` y los alias permitidos. |
| 9 | Destinatario rechazado. Revise dirección y permisos de retransmisión. |
| 10 | Fallo al transmitir datos o aceptación sin confirmar. Revise la respuesta antes de reenviar. |
| 11 | Tiempo agotado. Con libcurl 28 y SMTP 0 no hay respuesta SMTP registrada. Compare puertos y repita solo la conectividad. |
| 12 | Error al exportar. Revise nombre, permisos y espacio. Un envío pudo haber tenido éxito antes del fallo de exportación. |
| 13 | Códigos distintos entre intentos, incluso si todos fallaron. Si todos coinciden se devuelve ese código común. |

Véanse también el [informe técnico](etapas/26_mailcheck.md) y el
[registro de la jornada](registro_2026-12-17.md).
