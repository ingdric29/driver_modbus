# Etapa 5: validación y entrega de muestreo independiente

Fecha: 3 de diciembre de 2026, Caracas. Rama: automonitor-driver-V1.4.0.
Base de las cinco etapas: d8b10a4. Sin acceso cloud a los PLC físicos del usuario.

## Resultado cloud

PASS: install.sh --skip-packages --test-command-sql --test-s7-sql, 10/10 pasos,
salida 0. Dependencias existentes mediante INCLUDES/LIBS/S7_TEST_SYSROOT de
/workspace/driver-modbus-env. Configuración privada intacta (SHA256 igual al inicio).
No se ejecutó migración ni edición de configuración productiva.

Incluye unitarias ASan/UBSan, adquisición local y mixta, monitor/visor, pruebas
enlazadas TCP/RTU, SQL antiguo sin columna, SQL nuevo con NULL/overrides,
configuración inválida, histórico y rollback, alarmas/eventos Siemens, correos
TLS/AUTH local/externo, escritura y aislamiento de lecturas Modbus y distribución.
Evidencia: /workspace/driver-modbus-env/sampling-installer.log.

Los perfiles nuevos usan auditoría de instantáneos con microsegundos, verifican
publicaciones nuevas más frecuentes que histórico y evitan reescrituras de una
muestra lenta. Se verifica un mínimo histórico real de 5 s, además de pruebas
aceleradas con piso 0.5 s y período 0.6 s. Se mantiene un histórico de 30 s sin
hacer que la lectura espere ese tiempo. La vista real de migración conserva
filtros/seguridad y sus datos, con respaldo/hashes e idempotencia.

El parser de migración se verificó adicionalmente después de endurecer el rechazo
de UNION: los tests puros pasan y preservan la proyección canónica de la vista.

## Pendiente físico

Actualizar el checkout, compilar con install.sh --skip-packages, detener el driver
para desplegar bin completo, ejecutar la migración respaldada y añadir/editar una
sola vez periodo_lectura_general=1 en configdb.cfg, conservando el mínimo 5.
Reiniciar y comprobar períodos/origen en visor y fechas de ambas tablas; probar
ambas transiciones de alarma y confirmar recepción de correo. Medir carga de
CPU/MariaDB y duración real del ciclo; 1 segundo es un objetivo, no tiempo real.

Los cinco pasos tienen informes y commits separados. Guía y comandos completos:
[muestreo de lectura](../muestreo_lectura.md). No se actualiza automáticamente
la instalación activa ni se cambia la página. No requiere borrar históricos.
