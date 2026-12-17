# Diagnóstico de errores de MailCheck 1.0.0

17 de diciembre de 2026 · Rama `automonitor-driver-V1.4.0` · Base `68b271f`

## Observación de campo

En la instalación principal de la A030, la opción 5 de la interfaz por
secciones llegó a smtp.gmail.com en 465 y obtuvo MailCheck 7, libcurl 67 y
SMTP 535 en 407,54 ms. El registro confirma un rechazo de autenticación.
No contiene un código extendido ni permite atribuir el fallo a una clave
concreta. La prueba no envió mensajes. Esta evidencia es posterior al
[informe inicial](../registro_2026-12-17.md).

## Etapas

1. `4b3fe56` separa diagnóstico, descripción, causas posibles y recomendación.
2. `056d44a` filtra las respuestas SMTP y recoge códigos extendidos.
3. `59d54b1` muestra primero el resultado y reserva los detalles para
   las consultas ampliadas.
4. `6251af5` añade información a Markdown y JSON sin retirar campos previos.
5. `d6121ec` amplía las pruebas de privacidad, sesión y errores locales.
6. La documentación incluye el [manual](../mailcheck.md#diagnóstico),
   el README y este registro. Se mantienen versiones y códigos de salida.

## Evidencias y límites

En Cloud x86_64 se compiló con C++11, -Wall, -Wextra, -Wformat=2 y -Werror.
Pasaron 20/20 casos de MailCheck con optimización y los mismos 20 con ASan
y UBSan. Pasaron las cinco pruebas del transporte de correo del driver.
Los servidores locales simularon rechazo 535, ausencia de AUTH y fallo 454.
La consulta por 8 y ambas exportaciones conservaron un solo intento AUTH.
Se comprobó que una respuesta con dirección, clave ficticia, token y secuencia
de control no apareciera en pantalla ni en los informes. Solo se permite texto
original de una lista cerrada de frases. No se realizaron conexiones a Gmail
ni se modificó el emisor del driver. No se repitió el instalador SQL completo.

## Comprobación en ARM64

Desde una copia limpia de la rama en la Raspberry:

```bash
git pull --ff-only origin automonitor-driver-V1.4.0 &&
make -B bin/automonitor-mailcheck &&
python3 tests/test_mailcheck.py
```

La instalación completa con dependencias preparadas usa
`bash install.sh --skip-packages`. Para actualizar únicamente la utilidad
consulte la [copia con respaldo](../mailcheck.md#copia-a-la-instalación-principal).
Confirme el resumen y la opción 8 en la A030. El acceso correcto a Gmail
y la recepción real siguen pendientes.
