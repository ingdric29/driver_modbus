# Informe técnico de correo · V1.4.1

## Auditoría de f4a9d0d
- action_catalog carga accionactivar y acciondesactivar. cls_defalarmas selecciona la acción. Mantener ambas independientes.
- alarm_actions llama a libcurl dentro del bloqueo de comandos y agrega resultados por alarma. Separar cada destino y conservar el evento al encolar.
- enviarmail usa smtp_from como buzón incluso si contiene un nombre, calcula la fecha al transmitir y desactiva la validación del certificado. Corregir encabezados, TLS y límites.
- La plantilla distribuida ya omite Valor vacío. Verificar cero y texto en regresión.
- El alcance excluye persistencia, cambios de esquema, MailCheck y automonitorctl.

## Resultado en Linux x86_64 · 17 de diciembre de 2026

La rama automonitor-driver-V1.4.1 incorpora el envío asíncrono con una cola
acotada. Los estados de la cola son volátiles. El registro smtp.log permite
investigar un descarte, pero no recuperarlo después de reiniciar.

| Prueba | Resultado observado |
|---|---|
| Compilación y make test | Aprobadas las pruebas de transporte, adquisición local, estado, MailCheck, monitor, migración y arranque |
| Transporte SMTP local con ASan y UBSan | Nueve pruebas aprobadas, incluyendo certificado no confiable, STARTTLS obligatorio, 535, 554, 451, vigencia y desconexión después de DATA |
| test_full_email.py | Tres alarmas por dos directorios. Siete transmisiones con un rechazo temporal y seis aceptaciones. Tras restablecer la medición a 220, el reintento conservó 280.00 y mostró Restablecida sin generar otro correo |
| test_full_startup.py | 159 tags TCP, recarga de catálogo, monitor y cierre controlado |
| test_command_sql.py | Órdenes Modbus y tres mensajes por activación, desactivación y reactivación |
| test_s7_sql.py --alarms-events | Alarmas S7 y Modbus con recuperación y sin falsas transiciones |

El servidor SMTP, MariaDB y los equipos de estas pruebas se ejecutaron en
entornos locales de prueba. El calendario de integración se acortó a 0 y 4
segundos. Falta validar el calendario real en A030 y la entrega a un buzón
externo con esta versión. Las capturas anteriores de Gmail corresponden a
otro binario y a MailCheck.

[Guía de configuración](correo.md) · [Protocolo en Raspberry](validacion-raspberry-v1.4.1.md)
