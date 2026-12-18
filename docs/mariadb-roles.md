# Separación opcional de usuarios MariaDB · V1.4.2

El driver continúa leyendo db_usuario y db_clave. La instalación no cambia cuentas, permisos ni tablas. El operador puede mantener temporalmente el acceso compartido. Las claves presentes en Git deben rotarse incluso si se aplaza la separación.

## Preparación en banco

1. Inventariar operaciones del driver, scripts de mantenimiento y PHP. Revisar permisos efectivos, origen de conexión y si qrytablacom se ejecuta con privilegios del definidor o del invocador. Registrar la situación inicial en un lugar privado.
2. En una copia de pruebas, adaptar [la plantilla de roles](../sql/roles_locales.sql.example). Sustituir BD_LOCAL por el esquema local y ajustar tablas, columnas y roles opcionales. Verificar que los nombres estén libres. Las sentencias administrativas pueden confirmar parcialmente los cambios.
3. Crear dos cuentas nuevas sin permisos heredados, restringidas al origen necesario. Gestionar sus secretos fuera de Git y de la línea de comandos. El administrador conserva la gestión del esquema.
4. Asignar cada rol y activarlo por defecto para su cuenta. Ejemplo para una cuenta ficticia ya creada que conecta por TCP local.

```sql
GRANT am_driver_local TO 'usuario_driver'@'127.0.0.1';
SET DEFAULT ROLE am_driver_local FOR 'usuario_driver'@'127.0.0.1';
GRANT am_web_consulta TO 'usuario_web'@'127.0.0.1';
SET DEFAULT ROLE am_web_consulta FOR 'usuario_web'@'127.0.0.1';
```

5. Reconectar y verificar CURRENT_USER(), CURRENT_ROLE() y SHOW GRANTS. Confirmar adquisición, históricos, retención, alarmas, acuses y recarga. Probar en simulador que se rechace cambiar tbcmd.valor con ambos roles. Revisar cada operación opcional según el esquema.
6. Cambiar solo la cuenta del driver en su archivo privado durante una ventana autorizada. Mantener PHP con su configuración anterior hasta auditar formularios, autenticación y autorización de órdenes. El rol web de ejemplo solo permite consultas y bloquearía las escrituras actuales. La política de permisos web definitiva queda pendiente.
7. Tras validar ambos servicios, retirar privilegios obsoletos. Si falla la migración, restaurar la configuración con una cuenta autorizada vigente, reiniciar y comprobar telemetría. Revocar únicamente los roles nuevos tras comprobar sus dependencias. Nunca recuperar contraseñas comprometidas.

## Evidencia

En MariaDB temporal, dos usuarios distintos pudieron leer instantáneos y ninguno pudo modificar el valor de los comandos. El rol del driver permitió actualizar la columna de confirmación. Con ese rol, el driver cargó y recargó 600 señales Modbus TCP, publicó todas en SQL y procesó la acción de alarma del banco. Estas comprobaciones no cubren la aplicación PHP ni todos los perfiles industriales.
