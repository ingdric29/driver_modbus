# Validación en Raspberry Pi A030 · pendiente de ejecución

Objetivo de aceptación en Debian 13 aarch64. El driver d8b10a4 de la instalación
activa es anterior a esta rama. Revisar también los cambios de adquisición y
periodicidad antes de sustituirlo.

## Compilación aislada

Desde el repositorio de pruebas, con el árbol limpio, crear un directorio separado.

```bash
git fetch origin automonitor-driver-V1.4.1
git worktree add --detach ../automonitor-validacion-141 FETCH_HEAD
cd ../automonitor-validacion-141
make -j2
./bin/automonitorv1 --version
make test
```

Comprobar 1.4.1 y el commit de la rama. Registrar arquitectura, versión de
libcurl, fecha del sistema y estado del paquete ca-certificates. No copiar
configdb.cfg del repositorio sobre el archivo de la instalación.

## Pruebas de aceptación

1. Comprobar DNS, TLS y AUTH con MailCheck y la configuración del sitio.
   Usar `--full` para evitar envíos. Verificar que el nombre del certificado
   corresponda al servidor configurado.
2. En un banco con base de datos, dispositivos simulados y buzón controlado,
   ejecutar una sola instancia del driver desde bin. Conservar el diseño HTML,
   el remitente Automonitor y el buzón correcto en Reply-To. Verificar que
   Valor desaparezca sin medición y se conserve para 0.
3. Con desactivación deshabilitada, simular un rechazo 451 y restablecer la
   alarma antes del reintento. Debe llegar una activación con la hora y el valor
   originales, marcada Restablecida. Confirmar que no llega otro aviso.
4. Comprobar en log/smtp.log los intentos a los 0, 30, 120, 300 y 600 segundos
   bajo fallos temporales rápidos. Probar un 535 y verificar un solo intento.
   Confirmar continuidad del muestreo con el monitor existente.
5. Probar un reinicio con pendientes en el banco. Deben descartarse.
   Registrar recepción real por separado de la aceptación SMTP.

Conservar el ejecutable anterior, sus bibliotecas, la plantilla y el INI local.
Si se revierte, detener ordenadamente la instancia de prueba y recuperar el
conjunto anterior. Evitar dos drivers conectados al mismo equipo.
