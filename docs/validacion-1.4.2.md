# V1.4.2 en banco · 18 de diciembre de 2026

Se adelantó la eliminación del tope de 512 del [plan inicial](plan-v1.4.2.md).
No se aplican migraciones automáticas ni cambios en PHP.

## Antes de actualizar

- Respaldar el INI del sitio, ejecutable, bibliotecas y cursores en almacenamiento privado. Usar una carpeta nueva según el [README](../README.md). Git puede borrar un INI previamente versionado al cambiar de rama.
- Rotar todas las credenciales reales que figuraron en Git. Los commits antiguos, clones y ramas anteriores conservan copias. La exclusión de Git protege frente a incorporaciones accidentales futuras.
- Conservar las claves del INI antiguo. Comprobar db_usuario y presencia de db_clave. Si se habilita conexión externa comprobar dbext_usuario y dbext_clave. Para uso exclusivamente local fijar habilitar_acceso_externo=0. Se mantiene compatibilidad con contraseñas explícitamente vacías para bancos aislados. En producción usar claves robustas.
- Verificar permisos de lectura del usuario del servicio. Coordinar cualquier cambio de contraseña con PHP mientras comparta usuario. [Roles opcionales](mariadb-roles.md).
- Conservar los períodos actuales. El período general de la plantilla está comentado. Ante pérdida de señales detener la prueba, restaurar el conjunto anterior con credenciales vigentes y revisar el catálogo.

## Evidencia local

Compilación y make test satisfactorios. MariaDB temporal y simulador Modbus TCP, un dispositivo por prueba. Arranque, monitor y recarga con 159, 511, 512, 513, 600 y 1000 señales. La primera ejecución de 1000 terminó con 999 instantáneos en SQL. El monitor y el escritor avanzan de forma independiente. Se añadió una espera acotada antes de la recarga y se verificó publicación completa con 159, 513 y 1000 y con 600 usando el rol restringido. La causa exacta del primer cierre parcial no quedó demostrada.

La prueba de cobertura SQL puede repetirse ajustando CATALOG_TAGS en tests/test_full_startup.py, solo con MariaDB de pruebas reservada en el puerto 33077. El escenario SMTP integrado pasó con seis aceptaciones y un reintento.

Quedan pendientes carga sostenida y tiempos en Raspberry, varios equipos físicos, pruebas de escala RTU y RS232, permisos definitivos de PHP y política de escrituras aprobada por el responsable de planta. El dimensionamiento depende de la memoria y del rango de índices. Los resultados de cobertura no garantizan latencia a plena carga.
