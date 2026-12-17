# MailCheck 1.0.0 · AutoMonitor 1.4.0

## 1. Arquitectura
Se conserva bin/automonitor-mailcheck con un proceso C++11 independiente.
Se conserva --server con URL, IPv6 entre corchetes, --config, --ports y --timeout.
Sin argumentos se abre el menú. Los scripts deben usar --check.
El lector INI del driver determina la última sección ordenada. Se omiten
los valores predeterminados privados del driver. La configuración es de solo lectura.
El motor usa libcurl con TLS verificado. El diagnóstico ejecuta EHLO mediante CONNECT_ONLY.
AUTH requiere confirmación SMTP 235. Solo --send habilita el envío.
Se registran categorías, tiempos y capacidades conocidas, nunca conversaciones SMTP.
Las pruebas requieren servidores locales, certificados temporales y datos ficticios.

## 2. Implementa diagnóstico SMTP con TLS y confirmación de autenticación

En pruebas locales se observaron EHLO y STARTTLS en el orden previsto.
Los modos de autenticación terminaron en 235 sin crear sobres SMTP.
Solo el envío explícito produjo MAIL, RCPT y DATA. Se comprobó el rechazo
de certificados desconocidos y de servidores sin STARTTLS obligatorio.

## 3. Aísla la configuración temporal y protege las credenciales SMTP

El archivo de configuración queda en solo lectura. Los cambios temporales
de host, puerto, usuario o política TLS descartan la clave anterior.
La entrada oculta se comprobó con un pseudoterminal. Una clave temporal
solo se solicita en una terminal y nunca forma parte del comando.

## 4. Añade menú, argumentos, comparación concurrente y estadísticas de conectividad

Las cuatro operaciones de red comparten un motor. El menú mantiene los
últimos resultados en memoria. La comparación lanza hasta cinco conexiones
por ronda. Los tiempos DNS, TCP y TLS son marcas acumuladas de libcurl.
Las estadísticas de latencia consideran únicamente los intentos correctos.
El código 13 identifica resultados distintos en una misma ejecución.

## 5. Exporta informes privados Markdown y JSON con identificación y tiempos

La exportación usa log/ bajo la raíz de instalación, creación exclusiva
y permisos 0600. Se comprobaron Markdown, parseo JSON, ocultación de datos
de prueba, colisiones de nombres y rechazo de rutas externas.
El informe incluye nombres del host y servidor. Revíselo antes de compartir.

## 6. Pruebas
13 casos locales aprobados con el binario C++ y servidores efímeros, incluidos TLS, AUTH, sobres SMTP, envío, errores, menú, terminal y exportación.

## 7. Integración
Make compila el ejecutable y el instalador comprueba su versión. El paquete mantiene bin/automonitor-mailcheck. Pruebas del binario optimizado aprobadas.

## 8. Regresión en Debian 13 x86_64

MailCheck 1.0.0, libcurl 8.14.1, OpenSSL 3.5.7. Se ampliaron las 13 pruebas
a 15 con cambio de servidor y directorio de informes enlazado. Pasaron las
15 sobre un binario compilado con ASan, UBSan y advertencias como errores.
Se confirmó que --ask-pass requiere un usuario. --full incluye el detalle
de los tiempos y las capacidades sin requerir --verbose.

### Actualización desde una copia limpia de la rama

Comprobar primero la rama, el estado local y la disponibilidad de las
dependencias. Conservar configdb.cfg local y compilar en el destino ARM.

```bash
git status --short --branch
git switch automonitor-driver-V1.4.0
git pull --ff-only origin automonitor-driver-V1.4.0
bash install.sh --skip-packages
./bin/automonitor-mailcheck --version
```

Para repetir el perfil completo con MariaDB instalado y aislado, usar
`bash install.sh --skip-packages --test-command-sql --test-s7-sql`.
En Cloud activar antes `source /workspace/driver-modbus-env/activate.sh`.

### Pendiente en A030

Validar desde la red de la Raspberry sin cambiar el archivo privado.
Primero comprobar conectividad con --check --repeat 3 --interval 5.
Después usar --auth --ask-pass con una contraseña de aplicación nueva
y verificar 235. Solo con autorización expresa realizar --send --ask-pass
--to con una dirección de prueba controlada. Verificar aceptación y recepción.
No trasladar binarios x86_64 a ARM. Consultar [la guía](../correo.md).
La revisión del emisor del driver queda para después de la prueba física.

### Incidencia intermitente de regresión Siemens

El primer instalador llegó al paso 6 y falló en tests/test_s7_sql.py:196.
Tres de cuatro ejecuciones aisladas del mismo caso pasaron. En una ejecución
adicional con observación al fallar, tbinstantaneos contenía 42 y las seis
filas históricas de tbvalores contenían 4294967295. El disparador temporal
rechaza INSERT en tbvalores. En src/s7_sql.cpp el instantáneo se actualiza
en cada secuencia y la escritura histórica depende del vencimiento del periodo.
Esto es compatible con una actualización sin inserción histórica en ese ciclo.
La observación por sí sola no prueba la secuencia de transacciones.
Se recomienda sincronizar la inyección de fallo con un ciclo que vaya a
escribir ambas tablas y comprobar el rollback de ese ciclo. No se modificaron
la prueba Siemens, su aserción ni el driver. Una ejecución completa correcta
no descarta la intermitencia.

### Resultado final en Cloud

La segunda ejecución del instalador completó las 10 etapas con salida 0,
incluidas las 15 pruebas de MailCheck, perfiles SQL de Siemens y Modbus
y correo simulado. El SHA-256 de configdb.cfg se conservó. El ejecutable
distribuido es idéntico al probado y anuncia MailCheck 1.0.0. El paquete
no contiene configdb.cfg. No se enviaron mensajes externos.

### Corrección durante la validación A030

Se reprodujo en Cloud el aviso de formato no literal de strftime observado
en ARM64. Los dos formatos ahora son literales y se comprueba el resultado
de la conversión. Compilación x86_64 con -Wall -Wextra -Wformat=2 -Werror
y 15 pruebas aprobadas con TZ=America/Caracas, incluida la verificación
de fecha con zona y nombre automático. Recompilar en A030 con
`make -B bin/automonitor-mailcheck` tras actualizar la rama.

### Menú SSH
Opciones en filas separadas y tres grupos. Tras un resultado, Enter vuelve
al menú y el número ejecuta directamente otra opción. NO_COLOR desactiva
el color. Pruebas en Cloud con pseudoterminal, con y sin color, y 16 casos
aprobados. Pendiente de comprobar en la pantalla de A030.
