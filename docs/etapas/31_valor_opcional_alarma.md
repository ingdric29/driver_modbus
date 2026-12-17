# Valor opcional en los correos de alarma

En la rama automonitor-driver-V1.4.0, src/action_catalog.cpp carga
`tbdefalarmas.valorAlarma` en `clsvalorAlarma`. El campo `tag` se carga
por separado. En src/alarm_history.cpp, `valortag` es una variable local.

Al activar o desactivar una alarma, src/alarm_actions.cpp consulta la
medición mediante `leertag2` al preparar la notificación. Si la consulta
falla o la marca temporal no es positiva, el valor y la unidad quedan
vacíos. El correo por sí solo no distingue entre una alarma sin medición
asociada y una lectura no disponible.

El emisor omite la viñeta Valor de la plantilla distribuida si la medición
está vacía o solo contiene espacios en blanco. El tipo de dato no decide la
visibilidad. No se cambia la captura, el histórico, el transporte ni MailCheck.
Una plantilla personalizada que cambie el HTML de esa fila requiere revisión.

## Verificación y actualización

Seis pruebas de transporte con ASan y UBSan contra SMTP local. Se comprobó
el HTML recibido con valor vacío, espacios con unidad residual, 0.00, false
y 280 V. Los mensajes ordinarios conservan la comparación con el original.
Pendiente de validar en ARM64 con una alarma sin medición y otra con lectura.

Desde una copia de pruebas limpia de la rama, con dependencias preparadas:

```bash
git pull --ff-only origin automonitor-driver-V1.4.0 &&
bash install.sh --skip-packages
```

Se requiere el driver recompilado. Antes de sustituir el ejecutable activo,
revisar los cambios acumulados desde la versión instalada, respaldar la
instalación y planificar el reinicio sin instancias simultáneas.
