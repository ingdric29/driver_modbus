# Etapa 4: monitor y antigüedad de las muestras

Fecha: 3 de diciembre de 2026, Caracas. Rama: automonitor-driver-V1.4.0.

El monitor usa el período de lectura efectivo para la calidad/antigüedad.
Las muestras S7 para alarmas heredan esa frecuencia, conservando la regla de
antigüedad existente. No se cambia la planificación de evaluación de alarmas/eventos.
El visor muestra LEC.s y HIST.s; en texto incluye origen tag/general/legacy.
Histórico deshabilitado se distingue de un intervalo programado.

JSON versión 1 conserva period_s como lectura y agrega read_period_s,
read_period_source, configured_history_period_s, history_period_s e history_enabled.
El período histórico mostrado aplica el mínimo global; el configurado se conserva
aparte. Valores reales y condiciones de comunicación no se convierten en éxito
por editar las frecuencias. Clientes anteriores pueden ignorar los campos nuevos.

PASS: pruebas del visor, rendering anterior/nuevo, histórico deshabilitado,
selección por tag/general y comprobación de metadata en driver real. La regresión
completa mantiene alarmas mixtas, pérdida de muestra, eventos y correos.
Herramientas: Python/PTY/socket, monitor C++ y MariaDB/Snap7/SMTP temporales.
