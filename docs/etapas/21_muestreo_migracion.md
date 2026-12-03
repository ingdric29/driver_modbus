# Etapa 1: migración de período de lectura

Fecha: 3 de diciembre de 2026, Caracas. Rama: automonitor-driver-V1.4.0.
Base de la mejora: d8b10a4.

Se prepara tools/migrate-sampling-period.py para respaldo privado y migración
explícita de tbregistros.periodo_lectura (DECIMAL(10,3), NULL por defecto) y
qrytablacom, conservando su definición y añadiendo la proyección al final.
Se comprueba el esquema antes de modificar, se conservan valores existentes y
se señala el cambio en tbcambios. No se editan triggers, página ni configuración.
La migración no es invocada por el instalador.

PASS: tests puros de proyección, comillas, subconsultas y rechazo de vista no
compatible. En MariaDB temporal se verificaron filtros/filas originales,
respaldo/dump privado y hashes, NULL iniciales, segunda ejecución sin duplicados
ni pérdida de overrides y restauración de la vista anterior. Las pruebas SQL
viven en tests/sampling_profile.py, incorporadas al perfil de validación final.
Herramientas: Python, mariadb/mariadb-dump, XML, SHA256, MariaDB temporal.

DDL de tabla/vista no es atómico; no se borra automáticamente la columna ante
un fallo posterior. Los respaldos y result.json permiten revisar el estado.
No se ejecutó ninguna migración en la Raspberry ni en dbdevlog del usuario.

Uso y reversión: docs/muestreo_lectura.md. Esta etapa se entrega con las siguientes
etapas de código/monitor para que la instalación se haga sobre el estado final.
