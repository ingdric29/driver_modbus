# AutoMonitor Driver 1.4.1 · Auditoría de diseño y seguridad

**18 de diciembre de 2026 · Base revisada a958a80 · Revisión interna**

## Dictamen

Conservar la arquitectura modular y la compatibilidad del muestreo. Antes de ampliar funciones, proteger las credenciales, verificar la autorización de escrituras hasta el PLC y eliminar la posibilidad de que el operador desconozca una carga parcial del catálogo.

La revisión estática cubre el driver, README, documentación y pruebas disponibles. Se incorporan observaciones de A030 aportadas por el operador y pruebas locales anteriores. Quedan fuera el código web, los permisos efectivos, el firmware, la inspección de red y la verificación de credenciales. No se realizaron pruebas intrusivas. IEC 62443 y NIST SP 800-82 orientan las recomendaciones. Este informe no acredita cumplimiento normativo.

El operador confirma repositorio privado, MariaDB local, órdenes desde la web, red física compartida y hasta diez PM5500. Compartir infraestructura física admite segmentación lógica. La ubicación local de MariaDB tampoco demuestra que escuche exclusivamente en la Raspberry.

## Diseño frente a lo documentado

| Principio | Evidencia y evaluación | Mejora |
|---|---|---|
| Responsabilidad única | [Arquitectura](arquitectura.md) separa adquisición, persistencia, alarmas y comandos. La [cola SMTP](smtp-v1.4.1.md) ya descarga trabajo de los productores. | Incluir su ciclo de vida y descartes en el mapa de arquitectura. |
| Bajo acoplamiento e interfaces pequeñas | [globales.h](../src/include/globales.h) contiene 84 líneas con extern, entre ellas recursos y catálogos compartidos. Cambiar su vida útil afecta a varios trabajadores. | Documentar propiedad, orden de bloqueo y recarga. Encapsular recursos gradualmente con RAII, que vincula su liberación a la vida del objeto. |
| Extensibilidad y sustitución | Modbus y S7 mantienen recorridos específicos. [Muestreo](muestreo_lectura.md) comparte la selección del período. | Definir contratos comunes de calidad, frescura y errores, probados por protocolo. Conservar diferencias de transporte. |
| Evitar duplicación y complejidad innecesaria | MailCheck independiente y monitor de consulta. El selector de lectura concentra las prioridades. | Mantener una sola política por regla y evitar reescrituras globales. |
| Recuperación y trazabilidad | [Replicación](replicacion.md) conserva un cursor tras confirmar. Las ventanas y la cola de correo tienen garantías distintas. | Proteger el cursor durante limpieza y restauración. Documentar qué se pierde tras un reinicio. |

## Hallazgos por prioridad

La prioridad combina impacto y urgencia de verificación. Un riesgo potencial no demuestra una intrusión.

| Prioridad | Evidencia | Impacto y acción |
|---|---|---|
| Inmediata · secretos | configdb.cfg está en Git con campos sensibles poblados. src/config_file.cpp contiene valores predeterminados para contraseñas SQL. Vigencia desconocida. | Revisar accesos y rotar cualquier secreto operativo expuesto. Usar plantilla sin secretos y excluir archivos locales, copias y paquetes. El historial conserva versiones anteriores. |
| Inmediata · control industrial | [cls_cmd.cpp](../src/cls_cmd.cpp) valida habilitación, dirección y límites numéricos de FC06. [command_worker.cpp](../src/command_worker.cpp) evita ciertas repeticiones. La web puede originar órdenes. | Un valor representable puede ser peligroso para una consigna. Verificar identidad, autorización, equipo, registro, escala, límites físicos, vigencia y confirmación. Mantener enclavamientos independientes en PLC. Revisar también acciones automáticas CMD. |
| Alta · disponibilidad | [device_catalog.cpp](../src/device_catalog.cpp) limita conteo y carga a 512 por protocolo en MBTCP, MBSERIAL y RS232. | Una carga parcial puede omitir señales. Comparar filas habilitadas y cargadas por protocolo antes de declarar cobertura. No extrapolar el límite a S7. |
| Alta · red y base de datos | [sql_session.h](../src/include/sql_session.h) configura tiempos de espera sin exigir explícitamente TLS en esa ruta. Hay consultas preparadas en sql_repository.cpp. | Verificar escucha, permisos mínimos por servicio, acceso web y segmentación. Exigir protección autenticada si SQL cruza la red. Revisar las demás consultas por separado. |
| Alta · archivos y dependencias | [monitor_server.cpp](../src/monitor_server.cpp) restringe el socket a 0600. Permisos reales de servicio, bibliotecas, copias y logs pendientes. | Verificar propietario y escritura de binarios y bibliotecas. Inventariar versiones, parches y avisos de seguridad antes de atribuir vulnerabilidades. |
| Media · avisos | TLS de correo verificado, tiempos acotados y registro independiente. El estado de envío vive en memoria. | Un reinicio puede perder pendientes o volver a avisar una alarma activa. Distinguir aceptación SMTP, recepción y activación original. Aplazar persistencia al diseño SQL. |

## Evidencia operativa y límites

- A030 mostró 159 de 159 señales actuales de un PLC, cuatro errores acumulados y cero consecutivos. La vista completa sumó 580 filas. Falta desglosar por protocolo y habilitación. La captura no demuestra pérdida ni cumplimiento sostenido de períodos.
- Diez PM5500 con 60 señales habilitadas cada uno sumarían 600 si usan el mismo protocolo. Es un escenario ilustrativo. La carga depende también del bus, agrupación y frecuencia.
- El esquema antiguo y el INI sin período general conservaron los períodos heredados en pruebas locales Modbus TCP y S7. La selección sigue el orden individual, general opcional y período original. El mínimo histórico es independiente.
- En A030 se observó aceptación SMTP y recepción en Gmail con remitente correcto y Valor vacío oculto. El reinicio explica una posible nueva notificación. Queda pendiente probar fallos controlados y recuperación en banco físico.

[Plan de reducción de riesgos para V1.4.2](plan-v1.4.2.md)
