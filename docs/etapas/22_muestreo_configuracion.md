# Etapa 2: configuración y prioridad de lectura

Fecha: 3 de diciembre de 2026, Caracas. Rama: automonitor-driver-V1.4.0.

Se agrega periodo_lectura_general opcional en configdb.cfg. Ausente significa
sin override global; el archivo del usuario no se modifica. Selección común:
valor no NULL del tag, luego general, luego período anterior. Overrides explícitos
numéricos/positivos/finito, mínimo 20 ms y máximo un año; inválidos se rechazan.
El límite de capacidad decimal de SQL también aplica a la columna.

PASS: tests con reloj/valores puros para prioridades, NULL representado como
ausencia, decimales, límite, valores vacíos, cero/negativos/no finitos/texto y
conservación de períodos heredados de Modbus. Configuración global inválida
verificada también con proceso real. Se mantiene el mínimo histórico configurado
(5 s en la Raspberry), sin cambiar su valor predeterminado para otras instalaciones.

Herramientas: C++, ASan/UBSan en unitarias, INIReader existente, compilación Make.
La conexión de esta selección al catálogo y a los plazos se entrega en etapa 3.
Cambios de archivo requieren reinicio; cambios SQL usan recarga existente.
