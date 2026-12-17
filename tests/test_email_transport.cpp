// Archivo: test_email_transport.cpp
// Descripción: Comprueba transporte SMTP real contra servidores de prueba locales.
// Necesita: Compilación del runner correspondiente y datos aislados de prueba.
// Retornos: 0 al completar las comprobaciones; un error o aserción hace fallar la prueba.

#include "estructuras.h"
#include "globales.h"
#include "smtp_queue.h"
#include "smtp_transport.h"
#include <cassert>
#include <thread>
#include <chrono>
#include <curl/curl.h>
#include <iostream>
#include <string>
std::string GLOBAL_nombre_concentrador = "SMTP fixture";
// Freeze only the clock used in message text for the original/current comparison.
std::string fecha_para_emails_local() { return "Vie, 13 Nov 2026 13:00:00"; }
void imprimir_mensaje(std::string, GLOBAL_colores) {}
int enviar_email(storigen, stdestino);
int main(int argc, char** argv) {
    assert(smtp_retryable(CURLE_COULDNT_RESOLVE_HOST, 0, false));
    assert(smtp_retryable(CURLE_OPERATION_TIMEDOUT, 0, false));
    assert(!smtp_retryable(CURLE_OPERATION_TIMEDOUT, 354, true));
    assert(!smtp_retryable(CURLE_LOGIN_DENIED, 535, false));
    assert(!smtp_retryable(CURLE_PEER_FAILED_VERIFICATION, 0, false));
    assert(smtp_retryable(CURLE_LOGIN_DENIED, 454, false));
    if (argc != 3) return 2;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 3;
    storigen origin;
    if (std::string(argv[2]) != "untrusted") origin.ca_file = "../cert.pem";
    origin.smtp = argv[1];
    origin.from = "sender@example.invalid";
    origin.username = "fixture-user"; origin.password = "fixture-secret";
    stdestino destination;
    destination.context = "alarma=42 dispositivo=meter directorio=7 evento=activar";
    destination.to = "recipient@example.invalid";
    destination.cc = std::string(argv[2]) == "cc" ? "carbon@example.invalid" : "";
    destination.asunto = "SMTP transport fixture";
    destination.cuerpo2 = std::string(argv[2]) == "large"
        ? std::string(120000, 'X') + "END_LARGE_DESCRIPTION" : "voltage spike";
    destination.cuerpo3 = "280"; destination.cuerpo4 = "V";
    const std::string scenario(argv[2]);
    if (scenario == "empty" || scenario == "spaces") {
        destination.cuerpo3 = scenario == "empty" ? "" : " \t ";
        destination.cuerpo4 = scenario == "empty" ? "" : "UNIDAD_SIN_VALOR";
    } else if (scenario == "zero" || scenario == "false") {
        destination.cuerpo3 = scenario == "zero" ? "0.00" : "false";
        destination.cuerpo4.clear();
    }
    if (scenario == "retry" || scenario == "uncertain" || scenario == "permanent" || scenario == "expiry") {
        origin.from = "Automonitor";
        origin.username = "sender@example.invalid";
        origin.schedule = {0, 1};
        if (scenario == "expiry") origin.ttl = 1;
        destination.event_date = "ORIGINAL";
        destination.restored = std::make_shared<std::atomic<bool>>(false);
        curl_global_cleanup();
        SmtpWorker worker;
        submit_email(origin, destination);
        destination.cuerpo3 = "99";
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        destination.restored->store(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(1300));
        return 0;
    }
    const int result = enviar_email(origin, destination);
    std::cout << "RESULT=" << result << std::endl;
    curl_global_cleanup();
    return result;
}
