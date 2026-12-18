# V1.4.2 · Plan propuesto de seguridad y estabilidad

Base funcional a958a80. [Auditoría](auditoria-v1.4.1.md). Cada etapa tendrá un commit con pruebas y evidencia. La publicación de este plan no cambia la versión instalada.

| Etapa | Trabajo | Criterio de aceptación |
|---|---|---|
| 1. Compatibilidad | Registrar comportamiento de arranque, recarga, muestreo, correo y comandos en banco aislado. | INI y esquema antiguos funcionan con configuración explícita. Probar columna ausente, NULL, período general opcional y prioridad individual. Sin migración obligatoria. |
| 2. Credenciales | Inventariar dependencias de claves implícitas, preparar plantilla e instalación segura, retirar valores integrados y revisar paquetes. | Ensayar actualización con configuración ficticia. El archivo operativo sobrevive intacto. Si falta una clave requerida, diagnóstico sin secretos y sin conexión con credenciales predeterminadas. Las funciones opcionales deshabilitadas no bloquean la adquisición. |
| 3. Capacidad | Contar entradas habilitadas antes de cargar y comparar con las cargadas. Alertar ante exceso por protocolo. | Probar 511, 512, 513 y 600 entradas, además de catálogos mixtos. Evitar éxito silencioso. En recarga conservar el catálogo válido anterior ante rechazo. Acordar política de primer arranque antes de bloquear adquisición. |
| 4. Órdenes | Revisar web, SQL, acciones CMD y driver. Definir permisos por equipo, registros permitidos, escala, límites, vigencia y trazabilidad. | En simulador, una orden válida se ejecuta una vez. Las no autorizadas, vencidas o fuera de rango no llegan al equipo. Verificar pérdida de respuesta, fallo al confirmar en SQL y reinicio. Registrar resultado incierto sin repetir a ciegas. |
| 5. Entorno | Revisar cuentas, permisos de archivos y socket, exposición de servicios, segmentación y dependencias. | Matriz de accesos mínimos, inventario de versiones y hallazgos con responsables. Validar conectividad necesaria en banco antes de restringir la red. |
| 6. Liberación | Ejecutar regresión, fallos controlados y piloto autorizado. Actualizar README, arquitectura y registro de cambios. | Comparar lecturas, antigüedad, errores, órdenes y pendientes con la línea base. Ensayar reversión y documentar riesgos residuales antes del despliegue. |

## Decisiones del sitio

- Confirmar si hay credenciales operativas versionadas o instalaciones que dependen de claves predeterminadas. No adjuntar valores. Rotar las vigentes sin esperar la versión. Coordinar cualquier limpieza de historial aparte.
- Precisar alojamiento y exposición de la web, permisos de las cuentas SQL y quién autoriza registros y consignas. Solicitar una matriz anonimizada con unidades, escala y límites aprobados por el responsable industrial.
- Identificar Raspberry, RAM, transporte de PM5500, señales habilitadas por protocolo y período objetivo. Acordar respuesta al exceso de capacidad.
- Definir banco, ventana de mantenimiento y responsable de reversión. Conservar binario, bibliotecas, configuración protegida y cursores compatibles. Revertir si faltan señales, aparecen escrituras imprevistas o se degradan los límites acordados. No reactivar claves revocadas.

La capacidad dinámica, la persistencia de notificaciones y la reorganización global de módulos se planifican aparte. Si una instalación ya supera el límite, adelantar la solución de capacidad antes de desplegar allí.
