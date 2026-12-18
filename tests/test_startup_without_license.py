#!/usr/bin/env python3
# Archivo: test_startup_without_license.py
# Descripción: Comprueba arranque con claves antiguas ausentes, cero o inválidas.
# Necesita: Intérprete y dependencias del runner; consultar tests/README.md para el perfil SQL reservado.
# Retornos: 0 al completar las comprobaciones; un error o aserción hace fallar la prueba.

"""Exercise real startup with legacy license fields absent, zero or malformed.

Use only an isolated config and a closed loopback port. Reaching acquisition
configuration is the success criterion; a database connection failure remains
an expected nonzero application exit, not proof of a running acquisition loop.
"""
import pathlib
import socket
import subprocess
import sys
import tempfile

binary = pathlib.Path(sys.argv[1]).resolve(strict=True)
with tempfile.TemporaryDirectory(prefix="driver-startup-") as temporary, socket.socket() as reservation:
    base = pathlib.Path(temporary)
    (base / "run").mkdir()
    reservation.bind(("127.0.0.1", 0))
    port = reservation.getsockname()[1]
    config = f"""[DATABASE]
db_direccion=127.0.0.1
db_puerto={port}
db_nombre=startup_test
db_usuario=startup_test
db_clave=fixture-private-password
habilitar_acceso_externo=0
"""
    for label, legacy_keys in (
        ("absent", ""),
        ("zero", "clave1=0\nclave2=0\n"),
        ("malformed", "clave1=not-a-hex-key\nclave2=also-invalid\n"),
    ):
        (base / "configdb.cfg").write_text(config + legacy_keys)
        completed = subprocess.run(
            [str(binary)], cwd=base / "run", stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, timeout=10,
        )
        output = completed.stdout
        assert completed.returncode == 1, (label, completed.returncode, output)
        assert "[ INICIO ] Cargando catalogo" in output, (label, output)
        assert "SQLException" in output, (label, output)
        for section in ("INDUSTRIAL DRIVER", "CONFIGURACION", "INTERVALOS", "[ OK ] Configuracion cargada."):
            assert section in output, (label, output)
        assert "Deshabilitada" in output and "fixture-private-password" not in output
        assert "[ OK ] Trabajadores iniciados." not in output  # Database startup failed.

        for rejected in ("Ambas claves invalidas", "Invalid license key format", "License not activated"):
            assert rejected not in output, (label, output)
        print(f"PASS startup without license: {label} (expected database unavailable)")

    for incomplete in (config.replace("db_clave=fixture-private-password", ""),
                       config.replace("habilitar_acceso_externo=0", "habilitar_acceso_externo=1")):
        (base / "configdb.cfg").write_text(incomplete)
        result = subprocess.run([str(binary)], cwd=base / "run", capture_output=True, timeout=10)
        assert result.returncode != 0 and b"faltan credenciales SQL" in result.stdout + result.stderr
        assert b"fixture-private-password" not in result.stdout + result.stderr
