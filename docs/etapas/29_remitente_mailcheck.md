# Remitente alternativo en MailCheck 1.0.0

La A030 confirmó autenticación 235 con Gmail en 465. El intento de envío
se detuvo localmente con código 3 porque smtp_from identifica al equipo.

La herramienta resuelve el remitente por intento. Una dirección explícita
tiene prioridad y debe ser válida. En su ausencia se conserva el correo de
smtp_from o, si no es una dirección simple, se prueba el usuario SMTP.
No se cambia el archivo ni la rutina del driver.

Cloud x86_64, compilación con -Wformat=2 y -Werror. Pasaron 27 pruebas.
Se verificaron menú y CLI, sobre y cabecera, alias, configuración intacta
y rechazo antes de conectar cuando no hay dirección utilizable.
La [validación posterior en A030](30_validacion_gmail.md) confirmó la aceptación y la recepción.

Desde la raíz de la copia de pruebas en la rama 1.4.0:

```bash
git pull --ff-only origin automonitor-driver-V1.4.0 &&
make -B bin/automonitor-mailcheck &&
python3 tests/test_mailcheck.py
```

Para la instalación completa con dependencias ya disponibles usar
`bash install.sh --skip-packages`. Para actualizar solo la herramienta,
seguir la [guía de copia con respaldo](../mailcheck.md#copia-a-la-instalación-principal).
