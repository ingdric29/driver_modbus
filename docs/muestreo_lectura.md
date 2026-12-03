# Muestreo de lectura independiente del histórico

Rama de trabajo: automonitor-driver-V1.4.0.

## Reglas

Modo SQL, Modbus TCP/RTU y Siemens:

1. `tbregistros.periodo_lectura` positivo: período de lectura del tag (segundos).
2. Si es NULL o la columna no existe: `periodo_lectura_general` de configdb.cfg.
3. Sin configuración general: `tbregistros.periodo`, conservando la lectura anterior.

Los overrides explícitos admiten de 0.020 a 31536000 segundos, finitos y numéricos;
DECIMAL(10,3) limita además el valor almacenable por columna. Cero, negativos,
valores vacíos, no finitos o texto inválido producen error de configuración,
no fallback silencioso. Se valida también el período histórico. Los períodos
heredados válidos de Modbus no cambian si no hay override. El mínimo existente
Siemens de 20 ms sigue vigente. La precisión de milisegundos no garantiza que
PLC, red, bus, planificador o SQL cumplan esa frecuencia.

`tbinstantaneos` publica la última muestra válida nueva disponible, identificada
por secuencia, incluso si el valor no cambió. No vuelve a publicar periódicamente
una muestra vieja solo porque el escritor despertó. En sobrecarga se pueden
coalescer muestras intermedias: sigue siendo una tabla de último estado, no una
cola ilimitada de todas las lecturas.

`tbvalores` conserva el intervalo programado `max(periodo, mínimo global)`;
en la instalación del usuario el mínimo global sigue en 5 segundos. Se respetan
registrable, solocambios, ventanas/picos de Modbus y sus reintentos pendientes.
La primera publicación histórica válida mantiene el comportamiento inicial
existente; el intervalo limita las siguientes. Si se lee más lento que el
histórico, solo hay datos nuevos cuando una lectura los proporciona: no se
inventan muestras para completar los intervalos intermedios.

Alarmas y eventos conservan sus propios períodos de evaluación y usan las nuevas
muestras. La antigüedad del monitor y de las muestras S7 de alarmas se basa en
el período de lectura. Se mantienen el aislamiento de fallos y las esperas por
tag. No se modifica la escritura de órdenes hacia los dispositivos.

El modo local INI sin SQL conserva su campo `period`; no lee este nuevo parámetro.
RS232 conserva su adquisición anterior. La configuración es por modelo/tag,
compartida por los dispositivos que utilicen el mismo registro del modelo.

## Instalar y migrar

Actualizar y compilar en el checkout habitual:

```bash
cd "$HOME/driver_modbus_V1.3.0" &&
git fetch origin &&
git switch automonitor-driver-V1.4.0 &&
git pull --ff-only origin automonitor-driver-V1.4.0 &&
bash install.sh --skip-packages
```

El nombre del directorio puede ser el anterior. Ajustarlo si tu checkout tiene
otra ruta. install.sh no ejecuta migraciones ni sustituye bin de producción.
Con el driver detenido para el despliegue, desde ese checkout:

```bash
python3 tools/migrate-sampling-period.py --database dbdevlog --sudo
```

La herramienta hace preflight de la vista y columna, crea un respaldo privado
bajo `~/respaldos-driver/muestreo-*`, guarda dump de tbregistros, definición
original/propuesta y restauración de la vista, hashes SHA256SUMS y result.json.
Después agrega `periodo_lectura DECIMAL(10,3) NULL DEFAULT NULL` y la incorpora al
final de qrytablacom conservando las columnas previas, join/filtros, orden,
DEFINER, SQL SECURITY, algoritmo y charset. No cambia valores existentes.
Si la columna ya existe con otra definición o la vista no tiene una proyección
compatible, falla para revisión manual. Las ejecuciones repetidas conservan
overrides existentes y no duplican columnas.

Se incrementa cont_tbregistros (y fecha si existe) para señalar el cambio; no se
modifican los triggers. DDL de MariaDB no es una transacción conjunta: ante un
fallo puede quedar la columna nueva nullable. No se elimina automáticamente,
para no perder valores que otra aplicación pudiera haber configurado. Revisar
result.json y los respaldos si la herramienta termina con error. El script no
modifica configdb.cfg ni credenciales y no imprime datos de la tabla.

## Activar

Editar la configuración de la instalación activa:

```bash
nano "$HOME/automonitor/automonitor/apps/devlog.d/configdb.cfg"
```

Añadir o editar **una sola vez**, en la sección existente `[DATABASE]`:

```ini
periodo_lectura_general=1
```

Conservar el valor existente:

```ini
periodo_minimo_escritura_tbvalores=5
```

Desplegar bin completo (incluido bin/lib), preservando configdb.cfg, e iniciar
el driver como de costumbre. Un cambio del archivo de configuración requiere
reinicio. Sin el parámetro y con todos los overrides NULL la migración por sí
sola conserva la cadencia anterior. El parámetro general funciona también sin
migración; la columna/vista permiten las excepciones por tag.

Ejemplo de override explícito (ajustar tag/modelo real antes de ejecutar):

```sql
UPDATE tbregistros SET periodo_lectura=0.500
WHERE modelo='S7-1200_Rack' AND tag='test_real';
```

Para volver al valor general:

```sql
UPDATE tbregistros SET periodo_lectura=NULL
WHERE modelo='S7-1200_Rack' AND tag='test_real';
```

Los triggers existentes detectan UPDATE. En la configuración del usuario la
revisión SQL es cada 30 s, más el tiempo de recarga. No se cambia `periodo` para
ajustar lectura. Valores inválidos impiden cargar el catálogo, como los períodos
inválidos anteriores: comprobar el dato antes de guardarlo.

## Verificar

Desde la instalación activa:

```bash
./bin/automonitorv1 --version
./bin/automonitorctl --once --device PLC_TM172
./bin/automonitorctl --once --device Siemens_S7_1200
```

El visor muestra LEC.s y HIST.s, además del origen tag/general/legacy en modo
texto. JSON conserva period_s como lectura y añade read_period_s,
read_period_source, configured_history_period_s, history_period_s e history_enabled.
HIST.s es el intervalo programado con el mínimo global, no una promesa de filas
SQL por segundo. Un histórico deshabilitado aparece indicado.

Consultar sin credenciales:

```bash
sudo mariadb --table dbdevlog <<'SQL'
SELECT modelo,tag,periodo_lectura,periodo,registrable,solocambios
FROM tbregistros WHERE modelo IN ('TM172','S7-1200_Rack') ORDER BY modelo,id;
SELECT nombredispositivo,tag,fechatiempo,valorstr FROM tbinstantaneos
WHERE nombredispositivo IN ('PLC_TM172','Siemens_S7_1200') ORDER BY nombredispositivo,tag;
SELECT nombredispositivo,tag,COUNT(*) AS filas,MIN(fechatiempo),MAX(fechatiempo)
FROM tbvalores WHERE fechatiempo>=NOW()-INTERVAL 2 MINUTE
GROUP BY nombredispositivo,tag;
SQL
```

Para medir frecuencia se necesitan observaciones sucesivas y tags registrables;
solocambios puede suprimir filas legítimamente. Los timestamps actuales tienen
resolución de segundos: no permiten demostrar por sí solos tasas subsegundo.
Validar también alarmas/correos de ambas transiciones, carga de CPU/MariaDB,
fallo de un tag y recuperación. En cloud se usa una auditoría temporal con
microsegundos para verificar el recorrido completo.

## Reversión

Para volver a la selección anterior sin eliminar datos: quitar el parámetro
general, dejar periodo_lectura en NULL para los tags afectados y reiniciar.
La vista anterior puede restablecerse con el archivo qrytablacom.restore.sql:

```bash
sudo mariadb dbdevlog < /ruta/del/respaldo/qrytablacom.restore.sql
```

No restaurar el dump completo sobre datos que hayan cambiado sin revisar el
alcance: contiene estructura/datos de tbregistros. La restauración de la vista
no elimina la columna ni sus valores; S7 consulta la tabla directamente.
Para desactivar overrides en ambos protocolos usar NULL además de quitar el
parámetro general. No hay migración automática destructiva de reversión.

## Informes

[21 SQL](etapas/21_muestreo_migracion.md),
[22 configuración](etapas/22_muestreo_configuracion.md),
[23 adquisición/persistencia](etapas/23_muestreo_planificacion.md),
[24 monitor](etapas/24_muestreo_monitor.md),
[25 validación](etapas/25_muestreo_validacion.md).
