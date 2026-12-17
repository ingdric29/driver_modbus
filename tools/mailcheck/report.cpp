#include "mail.hpp"
#include <sys/utsname.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <ctime>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
using namespace std;
static string clean(string v) {
    for (auto &c : v)
        if (!isalnum((unsigned char)c) && string(" .-+:_/()").find(c) == string::npos)
            c = '_';
    return v;
}
enum class Stamp { Filename, Report };
static string stamp(Stamp kind, time_t t = time(nullptr)) {
    char buf[100];
    tm local;
    if (!localtime_r(&t, &local))
        throw 1;
    const auto length = kind == Stamp::Filename
                            ? strftime(buf, sizeof buf, "%Y%m%d_%H%M%S", &local)
                            : strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S %z", &local);
    if (!length)
        throw 1;
    return buf;
}
static const char *tip(int n) {
    static const char *tips[] = {"OK",
                                 "Error interno",
                                 "Argumentos",
                                 "Configuración",
                                 "Compruebe DNS",
                                 "Revise puerto y respuesta SMTP",
                                 "Revise certificado, reloj y modo TLS",
                                 "Revise usuario, contraseña de aplicación y métodos AUTH",
                                 "Revise remitente",
                                 "Revise destinatario",
                                 "Servidor rechazó el mensaje",
                                 "Tiempo agotado. Revise conectividad",
                                 "Error de exportación",
                                 "Resultados mixtos"};
    return tips[n];
}
static string checks(const Result &r) {
    ostringstream out;
    auto step = [&](const char *name, bool done, bool failed) {
        out << (done ? "[ OK ] " : failed ? "[ ERROR ] " : "[ OMITIDO ] ") << name << "\n";
    };
    bool connected = r.tcp > 0 || r.greeting;
    bool secure = r.security != "none" &&
                  (r.tls > 0 || (r.security == "tls" && r.greeting) || r.authenticated);
    step("Resolución DNS", r.dns > 0 || connected, r.code == 4);
    step("Conexión TCP", connected, r.transport == CURLE_COULDNT_CONNECT);
    step("Negociación TLS", secure, r.code == 6);
    step("Validación del certificado", secure, r.transport == CURLE_PEER_FAILED_VERIFICATION);
    step("Saludo SMTP", r.greeting, r.phase == "CONEXION" && r.code == 5 && connected);
    step("Autenticación", r.authenticated, r.code == 7 || r.phase == "AUTH");
    step("Remitente", r.mailAccepted, r.code == 8);
    step("Destinatario", r.recipientAccepted, r.code == 9);
    step("Aceptación del mensaje", r.phase == "DATA" && !r.code, r.code == 10);
    return out.str();
}
static string textReport(const Report &report, bool verbose, bool markdown) {
    ostringstream out;
    out << fixed << setprecision(2);
    if (markdown)
        out << "# AutoMonitor MailCheck 1.0.0\n\n";
    int ok = 0;
    double sum = 0, lo = 0, hi = 0;
    for (const auto &r : report.rows) {
        auto d = diagnose(r);
        double ms = r.total * 1000;
        if (!r.code) {
            if (!ok || ms < lo)
                lo = ms;
            hi = max(hi, ms);
            sum += ms;
            ++ok;
        }
        out << (markdown ? "## " : "\n") << (r.code ? "[ ERROR ] " : "[ OK ] ") << d.title << "\n"
            << d.description << "\n\n"
            << report.host << "  |  " << r.port << "  |  "
            << (r.security == "tls"    ? "TLS implícito"
                : r.security == "none" ? "Sin cifrado"
                                       : "STARTTLS")
            << "  |  " << ms << " ms\n";
        if (!r.code && r.security != "none")
            out << "TLS con certificado verificado\n";
        if (r.transport == CURLE_PEER_FAILED_VERIFICATION)
            out << "TLS: certificado no válido\n";
        if (verbose) {
            out << "\nCOMPROBACIONES\n" << checks(r);
            if (!d.causes.empty())
                out << "\nPosibles causas: " << d.causes << "\n";
        }
        if (!d.advice.empty())
            out << "Recomendación: " << d.advice << "\n";
        out << "\nEtapa " << r.phase << "  |  codigo=" << r.code << "  curl=" << r.transport
            << "  smtp=" << r.smtp << "\n";
        if (verbose) {
            if (!r.extended.empty())
                out << "Código extendido: " << r.extended << "\n";
            if (r.smtp)
                out << "Respuesta SMTP: "
                    << (r.reply.empty() ? "Texto omitido por seguridad" : r.reply) << "\n";
            out << "Tiempos acumulados (ms)  DNS " << r.dns * 1000 << "  TCP " << r.tcp * 1000
                << "  TLS " << r.tls * 1000 << "\n";
            if (!r.capabilities.empty())
                out << "Capacidades EHLO: " << r.capabilities << "\n";
        }
    }
    if (report.rows.size() > 1) {
        out << "\nÉxitos " << ok << "/" << report.rows.size() << " ("
            << 100. * ok / report.rows.size() << "%)";
        if (ok > 1)
            out << "  ms min/media/max " << lo << "/" << sum / ok << "/" << hi;
        out << "\nResultado " << report.status
            << (report.status == 13 ? " · Resultados mixtos" : "") << "\n";
    }
    if (verbose) {
        utsname u = {};
        uname(&u);
        auto info = curl_version_info(CURLVERSION_NOW);
        out << "\nSISTEMA\nMailCheck 1.0.0  |  " << stamp(Stamp::Report, report.started) << "  |  "
            << report.mode << "\n"
            << clean(u.nodename) << "  |  " << clean(u.sysname) << "  |  " << clean(u.machine)
            << "\nlibcurl " << clean(info->version) << "  |  "
            << clean(info->ssl_version ? info->ssl_version : "sin TLS") << "\n";
    }
    return out.str();
}
static string render(const Report &report, bool json, bool verbose) {
    utsname u = {};
    uname(&u);
    string os = u.sysname, line;
    ifstream release("/etc/os-release");
    while (getline(release, line))
        if (line.find("PRETTY_NAME=") == 0)
            os = line.substr(12);
    auto info = curl_version_info(CURLVERSION_NOW);
    ostringstream out;
    auto field = [&](string k, string v) {
        if (json)
            out << "\"" << k << "\":\"" << v << "\",\n";
        else
            out << k << " = " << v << "\n";
    };
    if (json)
        out << "{\n";
    else
        out << "# AutoMonitor MailCheck\n\n";
    field("version", "1.0.0");
    field("fecha", stamp(Stamp::Report, report.started));
    field("equipo", clean(u.nodename));
    field("arquitectura", clean(u.machine));
    field("sistema", clean(os));
    field("libcurl", clean(info->version));
    field("TLS", clean(info->ssl_version ? info->ssl_version : "sin TLS"));
    field("servidor", report.host);
    field("modo", report.mode);
    if (json)
        out << "\"intentos\":[\n";
    double sum = 0, lo = 0, hi = 0;
    int ok = 0;
    for (auto &r : report.rows) {
        auto ms = r.total * 1000;
        if (!r.code) {
            if (!ok || ms < lo)
                lo = ms;
            hi = max(hi, ms);
            sum += ms;
            ++ok;
        }
        out << fixed << setprecision(2);
        if (json) {
            if (&r != &report.rows.front())
                out << ",\n";
            out << "{\"puerto\":" << r.port << ",\"codigo\":" << r.code
                << ",\"curl\":" << r.transport << ",\"smtp\":" << r.smtp << ",\"seguridad\":\""
                << r.security << "\",\"etapa\":\"" << r.phase << "\",\"capacidades\":\""
                << r.capabilities << "\",\"detalle\":\"" << tip(r.code)
                << "\",\"dns_ms\":" << 1000 * r.dns << ",\"tcp_ms\":" << 1000 * r.tcp
                << ",\"tls_ms\":" << 1000 * r.tls << ",\"total_ms\":" << ms << "}";
        } else {
            out << "\n- " << r.port << " " << r.security << " " << r.phase << " codigo=" << r.code
                << " curl=" << r.transport << " smtp=" << r.smtp << " " << ms << " ms "
                << tip(r.code);
            if (!r.code && r.security != "none")
                out << " certificado verificado";
            if (r.transport == CURLE_PEER_FAILED_VERIFICATION)
                out << " certificado no valido";
            if (verbose)
                out << "\n  Tiempos acumulados en ms DNS " << r.dns * 1000 << " TCP "
                    << r.tcp * 1000 << " TLS " << r.tls * 1000 << " EHLO " << r.capabilities;
            out << "\n";
        }
    }
    double avg = ok ? sum / ok : 0, percent = 100. * ok / report.rows.size();
    if (json)
        out << "],\n\"resultado\":" << report.status << ",\"exitos\":" << ok
            << ",\"fallos\":" << report.rows.size() - ok << ",\"porcentaje\":" << percent
            << ",\"min_ms\":" << lo << ",\"media_ms\":" << avg << ",\"max_ms\":" << hi << "}\n";
    else
        out << "\nÉxitos " << ok << "/" << report.rows.size() << " (" << percent
            << "%)  ms exitosos min/media/max " << lo << "/" << avg << "/" << hi << "\nResultado "
            << report.status << " " << tip(report.status) << "\n";
    return out.str();
}
void display(const Report &r, bool verbose) { cout << textReport(r, verbose, false) << flush; }
void save(const Report &r, string name, string fmt) {
    if (fmt.empty())
        fmt = name.size() >= 5 && name.substr(name.size() - 5) == ".json" ? "json" : "md";
    if (fmt != "json" && fmt != "md")
        throw LocalError{12, "Formato no admitido."};
    string ext = "." + fmt;
    if (name.empty())
        name = "mailcheck_" + stamp(Stamp::Filename) + "_" + to_string(getpid()) + ext;
    if (name.size() <= ext.size() || name.front() == '.' || name.find('/') != string::npos ||
        clean(name) != name || name.substr(name.size() - ext.size()) != ext)
        throw LocalError{12, "Nombre de informe inválido."};
    auto data = render(r, fmt == "json", true);
    string dir = root() + "/log";
    if (mkdir(dir.c_str(), 0700) && errno != EEXIST)
        throw LocalError{12, "No se pudo crear log/."};
    int fd = open(dir.c_str(), O_RDONLY | O_NOFOLLOW | O_DIRECTORY);
    if (fd < 0)
        throw LocalError{12, "No se pudo abrir log/ de forma segura."};
    int file = openat(fd, name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    int reason = errno;
    close(fd);
    if (file < 0)
        throw LocalError{12, reason == EEXIST   ? "El archivo de diagnóstico ya existe."
                             : reason == ENOSPC ? "Espacio insuficiente."
                                                : "No se pudo crear el informe."};
    auto n = write(file, data.data(), data.size());
    if (close(file) || n != ssize_t(data.size()))
        throw LocalError{12, "Falló la escritura del informe."};
    cout << "Informe " << dir << "/" << name << "\n";
}

Diagnosis diagnose(const Result &r) {
    if (r.code == 7 && r.extended == "5.7.9")
        return {"Mecanismo de autenticación insuficiente",
                "El servidor exige un mecanismo más seguro.", "Política de acceso incompatible.",
                "Revise los métodos de autenticación admitidos."};
    if (r.code == 9 && r.extended == "5.1.1")
        return {"Buzón de destino inexistente", "El servidor no reconoce el buzón.",
                "Dirección incorrecta o buzón eliminado.",
                "Confirme la dirección con el destinatario."};
    if ((r.code == 9 || r.code == 10) && (r.extended == "5.2.2" || r.extended == "4.2.2"))
        return {"Buzón lleno", "El servidor informó de falta de espacio.",
                "Cuota del buzón agotada.", "Solicite espacio en el buzón antes de reintentar."};
    if (r.code && r.smtp >= 500 && r.extended == "5.7.1")
        return {"Operación no autorizada", "El servidor denegó la operación SMTP.",
                "Restricciones de acceso o retransmisión.",
                "Revise los permisos de la cuenta para esta operación."};
    switch (r.code) {
    case 0:
        if (r.phase == "DATA")
            return {"Mensaje aceptado", "El servidor aceptó los datos del mensaje.", "",
                    "Compruebe la recepción en el buzón."};
        if (r.authenticated)
            return {"Autenticación aceptada", "El servidor confirmó el inicio de sesión.", "", ""};
        return {"Conexión SMTP establecida", "El servidor respondió al saludo SMTP.", "", ""};
    case 4:
        return {"Error de resolución DNS", "No se pudo resolver el nombre del servidor.",
                "Nombre incorrecto o servicio DNS inaccesible.",
                "Compruebe el nombre y la resolución DNS del equipo."};
    case 5:
        if (r.networkError == ECONNREFUSED)
            return {"Conexión rechazada", "El intento de conexión TCP fue rechazado.",
                    "Puerto cerrado o filtro de red.", "Verifique el puerto y el servicio SMTP."};
        if (r.networkError == ENETUNREACH || r.networkError == EHOSTUNREACH)
            return {"Destino inaccesible", "El sistema no pudo alcanzar el destino.",
                    "Falta de ruta o interfaz desconectada.",
                    "Revise la red y la puerta de enlace."};
        if (r.smtp == 421)
            return {"Servicio SMTP no disponible", "El servidor interrumpió la sesión.",
                    "Mantenimiento o saturación.", "Espere antes de repetir la prueba."};
        if (r.transport == CURLE_WEIRD_SERVER_REPLY)
            return {"Respuesta SMTP inválida", "La respuesta no se pudo interpretar.",
                    "Protocolo o puerto incorrectos.", "Compruebe el servicio y el modo TLS."};
        return {"Fallo de conexión SMTP", "No se completó la comunicación con el servidor.",
                "Servicio inaccesible o sesión interrumpida.",
                "Revise puerto, red y disponibilidad del servicio."};
    case 6:
        if (r.transport == CURLE_PEER_FAILED_VERIFICATION)
            return {"Certificado no verificado", "La comprobación del certificado falló.",
                    "Fecha, nombre o cadena de confianza incorrectos.",
                    "Revise el reloj, el nombre del servidor y las CA."};
        if (r.transport == CURLE_SSL_CACERT_BADFILE)
            return {"Archivo de CA inválido",
                    "No se pudo cargar el archivo de autoridades de confianza.",
                    "Ruta incorrecta, permisos o formato inválido.",
                    "Revise SSL_CERT_FILE y el formato PEM."};
        if (r.transport == CURLE_USE_SSL_FAILED)
            return {"STARTTLS no disponible", "No se pudo activar el cifrado obligatorio.",
                    "Extensión ausente o rechazada.", "Confirme que el puerto admite STARTTLS."};
        return {"Negociación TLS fallida", "No se estableció una sesión cifrada.",
                "Puerto o protocolo incompatibles.", "Compruebe el modo TLS y el puerto."};
    case 7:
        if (r.smtp == 535)
            return {"Autenticación rechazada",
                    "El servidor SMTP rechazó las credenciales presentadas.",
                    "Usuario incorrecto, clave inválida o revocada, o restricciones de acceso.",
                    "Verifique el usuario, la contraseña y los permisos SMTP."};
        if (r.smtp == 454)
            return {"Autenticación temporalmente no disponible",
                    "El servidor informó de un fallo temporal.",
                    "Servicio de autenticación ocupado o restringido.",
                    "Espere antes de reintentar."};
        if (r.smtp == 534 || r.smtp == 538 || r.smtp == 530)
            return {"Autenticación no permitida", "El servidor exige otras condiciones de acceso.",
                    "Política de seguridad o mecanismo no admitido.",
                    "Consulte los requisitos de acceso y cifrado del servidor."};
        if (r.smtp == 504)
            return {"Método de autenticación no admitido",
                    "El servidor rechazó el mecanismo solicitado.", "Métodos incompatibles.",
                    "Revise los mecanismos AUTH permitidos."};
        return {"Autenticación sin confirmar", "No se obtuvo la confirmación SMTP 235.",
                "AUTH no disponible o métodos incompatibles.",
                "Revise las capacidades y la política SMTP."};
    case 8:
        return {"Fallo del remitente", "No se confirmó la dirección de origen.",
                "Dirección inválida o alias no autorizado.", "Revise el remitente y sus permisos."};
    case 9:
        return {"Fallo del destinatario", "No se confirmó la dirección de destino.",
                "Buzón no disponible o retransmisión restringida.",
                "Revise el destinatario y los permisos de envío."};
    case 10:
        if (r.smtp >= 400)
            return {"Mensaje rechazado", "El servidor rechazó la operación DATA.",
                    "Restricciones de contenido, tamaño o cuota.",
                    "Revise la respuesta y los límites del servidor."};
        return {"Envío sin confirmar", "No se confirmó la aceptación del mensaje.",
                "Interrupción de la transferencia.", "Compruebe la recepción antes de reenviar."};
    case 11:
        return {"Tiempo de espera agotado", "La operación superó el límite configurado.",
                "Latencia de red o servidor sin respuesta.",
                "Repita solo la prueba de conexión y revise el tiempo límite."};
    default:
        return {"Error interno", "No se completó la operación.", "Fallo de inicialización.",
                "Compruebe las versiones instaladas."};
    }
}
