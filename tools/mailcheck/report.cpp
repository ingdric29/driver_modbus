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
void display(const Report &r, bool verbose) { cout << render(r, false, verbose) << flush; }
void save(const Report &r, string name, string fmt) {
    if (fmt.empty())
        fmt = name.size() >= 5 && name.substr(name.size() - 5) == ".json" ? "json" : "md";
    if (fmt != "json" && fmt != "md")
        throw 12;
    string ext = "." + fmt;
    if (name.empty())
        name = "mailcheck_" + stamp(Stamp::Filename) + "_" + to_string(getpid()) + ext;
    if (name.size() <= ext.size() || name.front() == '.' || name.find('/') != string::npos ||
        clean(name) != name || name.substr(name.size() - ext.size()) != ext)
        throw 12;
    auto data = render(r, fmt == "json", true);
    string dir = root() + "/log";
    if (mkdir(dir.c_str(), 0700) && errno != EEXIST)
        throw 12;
    int fd = open(dir.c_str(), O_RDONLY | O_NOFOLLOW | O_DIRECTORY);
    if (fd < 0)
        throw 12;
    int file = openat(fd, name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    close(fd);
    if (file < 0)
        throw 12;
    auto n = write(file, data.data(), data.size());
    if (close(file) || n != ssize_t(data.size()))
        throw 12;
    cout << "Informe " << dir << "/" << name << "\n";
}
