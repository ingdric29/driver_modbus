# Ayuda integrada de MailCheck 1.0.0

Rama `automonitor-driver-V1.4.0`, base `a2b82d9`.

- `a1fbb7f` incorpora la guía rápida de 23 líneas, el manual completo y
  ocho temas. El catálogo distingue la salida del proceso, el transporte
  libcurl, la respuesta SMTP y el estado extendido.
- `b331d26` añade H al menú y navegación por número o nombre. La lectura
  interactiva pausa cada 19 líneas y conserva el último resultado.
- [Manual de operación](../mailcheck.md#ayuda) y README actualizados.

## Validación

En Cloud x86_64 se compiló con C++11 y -Wall -Wextra -Wformat=2 -Werror.
Pasaron 23/23 pruebas optimizadas y 23/23 con ASan y UBSan. Se verificaron
la ayuda sin INI, las categorías, el límite de 79 columnas de texto, los
temas inválidos y la navegación sin enviar comandos al servidor local.
Consultar ayuda tras AUTH y revisar el resultado mantuvo un solo intento.
Se verificó el color en pseudoterminal con y sin NO_COLOR.
No se cambió el driver. Queda comprobar la presentación en la A030.

## Actualización y comprobación en la Raspberry

Desde una copia limpia de la rama indicada:

```bash
git pull --ff-only origin automonitor-driver-V1.4.0 &&
make -B bin/automonitor-mailcheck &&
python3 tests/test_mailcheck.py &&
./bin/automonitor-mailcheck --help errors
```

La instalación completa con dependencias disponibles se ejecuta mediante
`bash install.sh --skip-packages`. Para sustituir solo MailCheck, seguir
la [copia con respaldo](../mailcheck.md#copia-a-la-instalación-principal).
