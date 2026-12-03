# Etapa 3: lectura, instantáneos e histórico separados

Fecha: 3 de diciembre de 2026, Caracas. Rama: automonitor-driver-V1.4.0.

Modbus TCP/RTU usa un período efectivo de lectura separado de periodo histórico.
El catálogo detecta periodo_lectura por metadata opcional de qrytablacom. Siemens
hace lo propio sobre tbregistros; Tag.period pasa a ser adquisición y conserva
history_period independiente. Esquemas anteriores siguen admitidos. RS232 y
modo local INI conservan la configuración anterior.

Los instantáneos se publican por secuencia nueva; no se reproduce una muestra
vieja al despertar el escritor. SQL opera sobre snapshots y confirma la secuencia
almacenada sin marcar como escrita una muestra posterior concurrente. Si hay
sobrecarga se conserva la última disponible, no una cola infinita de instantáneos.
Se mantienen reintentos pendientes y reglas de histórico con max(periodo,mínimo),
registrable, solocambios y ventanas/picos. La lectura más lenta limita los datos
nuevos disponibles; no se fabrican muestras para un histórico más rápido.

PASS en proceso real mixto: NULL/general, overrides, esquemas anteriores,
instantáneos más rápidos que histórico, falta de repetición de muestras lentas,
mínimo de 5 s real y períodos históricos de 30 s, cambios SQL/recarga, datos
inválidos, registrable/solocambios y fallo de PLC sin muestras nuevas falsas.
Se conservan las pruebas de rollback/reintento y alarmas de las etapas previas.
Herramientas: driver C++, libmodbus/Snap7 loopback, MariaDB temporal y auditoría SQL.
Sin cambios en órdenes de escritura ni programa del PLC.
