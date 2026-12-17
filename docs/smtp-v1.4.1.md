# Informe técnico de correo · V1.4.1

## Auditoría de f4a9d0d
- action_catalog carga accionactivar y acciondesactivar. cls_defalarmas selecciona la acción. Mantener ambas independientes.
- alarm_actions llama a libcurl dentro del bloqueo de comandos y agrega resultados por alarma. Separar cada destino y conservar el evento al encolar.
- enviarmail usa smtp_from como buzón incluso si contiene un nombre, calcula la fecha al transmitir y desactiva la validación del certificado. Corregir encabezados, TLS y límites.
- La plantilla distribuida ya omite Valor vacío. Verificar cero y texto en regresión.
- El alcance excluye persistencia, cambios de esquema, MailCheck y automonitorctl.
