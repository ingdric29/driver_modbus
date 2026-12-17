#!/usr/bin/env bash
# Archivo: run_email_test.sh
# Descripción: Comprueba comparación del emisor y regresiones SMTP con servidores locales.
# Necesita: Intérprete y dependencias del runner; consultar tests/README.md para el perfil SQL reservado.
# Retornos: 0 al completar las comprobaciones; un error o aserción hace fallar la prueba.

set -euo pipefail
cd "$(dirname "$0")/.."
test_dir=$(mktemp -d /tmp/driver-email.XXXXXX)
trap 'rm -rf "$test_dir"' EXIT
read -r -a extra_cpp <<< "${CPPFLAGS:-}"
read -r -a extra_ld <<< "${LDFLAGS:-}"
read -r -a extra_flags <<< "${TEST_CXXFLAGS:--fsanitize=address,undefined -fno-omit-frame-pointer}"
"${CXX:-g++}" -std=c++11 -pthread -Isrc/include -I/usr/include/modbus "${extra_cpp[@]}" "${extra_flags[@]}" \
    tests/test_email_transport.cpp src/enviarmail.cpp src/smtp_queue.cpp src/cls_logger.cpp \
    "${extra_ld[@]}" -lcurl -lboost_filesystem -lboost_system -o "$test_dir/test-email"
# Fixture copied verbatim from 0c80b7f:src/enviarmail.cpp; works without Git history.
"${CXX:-g++}" -std=c++11 -pthread -Isrc -Isrc/include -I/usr/include/modbus "${extra_cpp[@]}" "${extra_flags[@]}" \
    tests/test_email_transport.cpp tests/fixtures/original_enviarmail.cpp tests/fake_email.cpp src/cls_logger.cpp \
    "${extra_ld[@]}" -lcurl -lboost_filesystem -lboost_system -o "$test_dir/original-email"
python3 tests/test_email_transport.py "$test_dir/test-email" "$test_dir/original-email"
