# Aislamiento y diagnóstico de lecturas Modbus

Fecha: 3 de diciembre de 2026 (Caracas).
Rama: `automonitor-driver-V1.4.0`. Base: `4fb0184`.

## Evidencia y objetivo

En Raspberry A029, con concentrador CHUAA01, el tag iStaEvap2 (TM172,
registro 9009, HR/WORD) fallaba reiteradamente y muchos tags posteriores
quedaban con rc=-3, incluso sin primera muestra. La prueba directa del usuario
obtuvo valor 50 del registro 16389 en 11,7 ms y excepción Modbus 2 del 9009 en
110,6 ms. El usuario confirmó que la variable se eliminó del PLC.

El código usaba timeout por defecto de 90 ms, reintentaba lecturas sobre el
mismo stream y avanzaba el período incluso cuando no había podido enviar una
lectura por backoff. La precarga podía insistir en agrupar un rango problemático.
El diagnóstico genérico no distinguía timeout de dirección ilegal.

Se corrige la propagación del fallo y su diagnóstico. No se modifica ni elimina
el registro SQL de iStaEvap2 y no se cambia el programa del PLC.

## Cambios

1. `ReadRecovery` por tag, independiente de los contadores heredados de equipo.
   - rc=-3: conservar vencimiento de adquisición, comprobar tras 100 ms.
   - Fallo real: espera por tag de 1/2/4/8/16/30 s, con máximo de 30 s.
   - Se respeta también el período del tag; si es mayor que esa espera, gobierna
     el período. Éxito elimina espera progresiva y vuelve a la planificación normal.
   - La suspensión heredada rc=-2 conserva su tratamiento y período anteriores.
2. Tags pendientes se atienden por vencimiento más antiguo, con desempate por
   índice del catálogo. Un tag omitido conserva prioridad sobre la próxima prueba
   de uno que ya falló. La espera del trabajador considera ambas fechas y evita
   un bucle activo sobre tags retenidos. MBTCP local INI aplica la misma política.
3. Cada lectura individual termina después de un intercambio fallido. Timeout
   o error de transporte invalida el enlace; no se repiten tres lecturas sobre
   la conexión que puede contener una respuesta tardía. No se cambian FC06 ni
   sus reintentos de escritura existentes.
4. Precarga fallida se desactiva durante 30 s para ese grupo endpoint/esclavo/función
   y se vuelve a lectura individual. Los tags con fallos pendientes no se agrupan.
   Un timeout de precarga invalida el enlace y detiene ese rango; una excepción
   válida conserva el enlace y permite usar los bloques válidos del ciclo.
   La caché mantiene su aislamiento por sesión: no se mezclan respuestas previas
   con una reconexión nueva.
5. `Modbus READ` y `Modbus PREFETCH` registran errno, excepción Modbus, texto,
   destino/grupo, operación, registro/rango, llamadas, cantidad y timeout. READ
   incluye tag/dispositivo/esclavo y decisión keep_link/reconnect. errno se
   captura justo al retornar libmodbus. El visor muestra diagnóstico del tag,
   conserva el último valor/edad y lo limpia al recuperarse.

## Compatibilidad y límites

- Sin cambios de esquema SQL, configuración, dirección del PLC ni sitio web.
  Se conserva configdb.cfg; no se cambia modbus_timeout_us ni su defecto de 90000.
- Sin cambios en Snap7, interpretaciones, escalamiento, valores almacenados,
  períodos históricos, expresiones ni política de notificación de alarmas.
- E cuenta fallos reales; rc=-3 sigue contabilizándose aparte en P. El tiempo
  retenido por la política por tag no genera publicaciones artificiales.
- Un tag inválido permanece ERROR y puede mantener el dispositivo DEGRADADO.
  No se pretende obtener 159/159 tags válidos incluyendo una variable eliminada.
  Las alarmas que necesitan ese tag siguen sin evaluar; las de muestras válidas
  continúan. No se fabrican valores para dar por evaluada una alarma.
- La recuperación sigue siendo secuencial por protocolo/enlace. No se implementa
  un trabajador por equipo ni una garantía universal de latencia ante fallos
  simultáneos, bloqueo de conexión del sistema o límites físicos del PLC/bus.
- Tras una respuesta ilegal tardía el primer resultado puede seguir siendo
  timeout: se informa lo recibido por el driver, sin inventar un código 2 que
  llegó después del límite. La prueba rápida del fixture verifica también la
  recepción explícita de excepción 2 y conservación del enlace.
- Ante un fallo de transporte puede haber un retraso temporal del resto del enlace;
  se evita que los tags pierdan repetidamente su turno y un período completo.

## Verificación

Herramientas: install.sh/Make, C++, libmodbus, ASan/UBSan unitarios, Python,
MariaDB y PLC Modbus/SMTP TLS temporales, pseudoterminal RTU y fixtures Snap7.
No se accede desde cloud al hardware del usuario ni a sus credenciales.

```bash
bash install.sh --skip-packages --test-command-sql --test-s7-sql
```

Dependencias cloud mediante INCLUDES/LIBS/S7_TEST_SYSROOT preparados bajo
/workspace/driver-modbus-env. Pruebas específicas:

- Reloj simulado: período de 900 s no consumido por omisión, espera de 100 ms,
  backoff por fallo hasta 30 s y reinicio por éxito.
- Respuesta ilegal tardía del 9009; fallo de rango agrupado; tag vecino con
  período 20 s leído antes de 4 s; destino independiente con lecturas continuas.
- READ de una llamada con errno 110 y motivo; luego excepción 2 con diagnóstico
  visible, sin dato inventado; intentos separados en vez de repetición inmediata.
- CMD de alarma y dos correos TLS reales de activación/desactivación durante fallos.
- Recuperación sin reiniciar al restaurar el registro del fixture; diagnóstico
  limpiado y errores consecutivos reiniciados; cierre interrumpible.
- TCP/RTU enlazados: errno/excepción de lectura capturados antes de logging.
- Regresión completa de órdenes, aislamiento de catálogos, correo local/externo,
  Siemens, histórico, monitor, empaquetado y licencias.

Resultado final: **PASS**, instalador con 10/10 pasos y salida 0. Pasaron las
unitarias ASan/UBSan, pruebas enlazadas TCP/RTU, adquisición local, Snap7, SQL
mixto, alarmas/eventos Siemens y los cuatro perfiles de órdenes/lecturas
(local, externo, recuperación de escrituras y aislamiento de lecturas).

Evidencia cloud: `/workspace/driver-modbus-env/read-isolation-installer.log`.
El perfil nuevo confirma dos correos TLS de transición durante los fallos,
una acción CMD Modbus, recuperación del tag sin reiniciar y cierre interrumpible.
configdb.cfg conserva el SHA-256 inicial, sin modificaciones.

## Actualizar y validar en Raspberry

```bash
cd "$HOME/driver_modbus_V1.3.0" &&
git fetch origin &&
git switch automonitor-driver-V1.4.0 &&
git pull --ff-only origin automonitor-driver-V1.4.0 &&
bash install.sh --skip-packages
```

El nombre de la carpeta es el checkout anterior; ajustar la ruta si se cambió.
El instalador no reemplaza bin en la instalación activa. Desplegar bin completo,
incluido lib, con el driver detenido, manteniendo su configdb.cfg.

Desde la instalación activa, después de reiniciar:

```bash
./bin/automonitorv1 --version
./bin/automonitorctl --once --device PLC_TM172
grep -aE 'Modbus (READ|PREFETCH)' log/devlog.log | tail -n 30
```

Esperado: iStaEvap2 puede continuar ERROR, pero los tags sanos posteriores deben
obtener valores y actualizarse según sus períodos; las alarmas con esas muestras
deben evaluarse. Verificar recepción de correos con una condición autorizada.
La validación física de esta corrección queda pendiente de los resultados del usuario.
