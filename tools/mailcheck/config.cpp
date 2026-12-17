#include "mail.hpp"
#include "INIReader.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <termios.h>
#include <signal.h>
#include <iostream>
#include <climits>
string root() {
    char path[PATH_MAX];
    auto n = readlink("/proc/self/exe", path, sizeof path);
    if (n <= 0 || n >= PATH_MAX)
        throw 3;
    string dir(path, n);
    dir.resize(dir.rfind('/'));
    return dir.substr(0, dir.rfind('/'));
}
int number(const string &v, int low, int high) {
    if (v.empty() || v.size() > 9 || v.find_first_not_of("0123456789") != string::npos)
        throw 2;
    int i = std::stoi(v);
    if (i < low || i > high) {
        if (high == 65535)
            throw LocalError{2, "Puerto fuera del intervalo 1–65535."};
        if (high == 30)
            throw LocalError{2, "El tiempo de espera debe estar entre 1 y 30 segundos."};
        throw LocalError{2, "Número de rondas o intervalo fuera de rango."};
    }
    return i;
}
void endpoint(Settings &s, string v) {
    Settings next = s;
    if (v.compare(0, 8, "smtps://") == 0) {
        next.security = "tls";
        next.port = 465;
        v.erase(0, 8);
    } else if (v.compare(0, 7, "smtp://") == 0) {
        next.security = "starttls";
        next.port = 25;
        v.erase(0, 7);
    }
    if (!v.empty() && v.back() == '/')
        v.pop_back();
    if (v.empty() || v.find_first_of("/@?#") != string::npos)
        throw 3;
    auto sep = v.find(':', v[0] == '[' ? v.find(']') : 0);
    if (sep != string::npos) {
        next.port = number(v.substr(sep + 1), 1, 65535);
        v.resize(sep);
    }
    if (v.empty() || v.size() > 253)
        throw 3;
    if (v[0] == '[') {
        in6_addr addr;
        if (v.back() != ']' || inet_pton(AF_INET6, v.substr(1, v.size() - 2).c_str(), &addr) != 1)
            throw 3;
    } else
        for (unsigned char c : v)
            if (!isalnum(c) && c != '.' && c != '-')
                throw 3;
    if (v != s.host || next.port != s.port || next.security != s.security)
        next.pass.clear();
    next.host = v;
    s = next;
}
void load(Settings &s, const string &path) {
    if (access(path.c_str(), R_OK))
        throw LocalError{3, errno == ENOENT ? "Archivo de configuración no encontrado."
                                            : "No se puede leer el archivo de configuración."};
    INIReader ini(path);
    auto sections = ini.GetSections();
    if (ini.ParseError() || sections.empty())
        throw LocalError{3, "Archivo INI inválido o sin secciones."};
    auto field = [&](string key) { return ini.Get(*sections.rbegin(), key, ""); };
    auto url = field("smtp_servidor");
    if (url.empty())
        throw LocalError{3, "Falta smtp_servidor."};
    if (url.find("smtp://") != 0 && url.find("smtps://") != 0)
        throw 3;
    try {
        endpoint(s, url);
    } catch (int) {
        throw 3;
    }
    s.user = field("smtp_usuario");
    s.pass = field("smtp_pass");
    s.from = field("smtp_from");
}
void identity(Settings &s, const string &user) {
    if (s.user != user)
        s.pass.clear();
    s.user = user;
}
void password(Settings &s) {
    if (!isatty(STDIN_FILENO))
        throw LocalError{3, "La contraseña requiere una terminal interactiva."};
    termios saved;
    if (tcgetattr(0, &saved))
        throw 3;
    auto hidden = saved;
    hidden.c_lflag &= ~(ECHO | ECHONL);
    sigset_t block, old;
    sigemptyset(&block);
    for (int sig : {SIGINT, SIGTERM, SIGTSTP, SIGHUP, SIGQUIT})
        sigaddset(&block, sig);
    if (sigprocmask(SIG_BLOCK, &block, &old))
        throw 3;
    bool ok = !tcsetattr(0, TCSAFLUSH, &hidden);
    if (ok) {
        std::cerr << "Contraseña temporal (oculta): " << std::flush;
        ok = bool(std::getline(std::cin, s.pass));
        tcsetattr(0, TCSANOW, &saved);
    }
    sigprocmask(SIG_SETMASK, &old, nullptr);
    std::cerr << "\n";
    if (!ok || s.pass.empty())
        throw LocalError{3, "No se obtuvo la contraseña."};
}
static bool mailbox(const string &v) {
    auto at = v.find('@');
    return at != string::npos && at > 0 && at + 1 < v.size() && at == v.rfind('@') &&
           v.size() <= 254 &&
           v.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.+_@-") ==
               string::npos;
}
bool useUserAsSender(const Settings &s) {
    return !s.explicitFrom && !mailbox(s.from) && mailbox(s.user);
}
void validate(const Settings &s, const string &mode) {
    if (s.host.empty() || (s.security != "tls" && s.security != "starttls" && s.security != "none"))
        throw 3;
    if (mode == "check")
        return;
    if (mode == "send" && !mailbox(s.from))
        throw LocalError{3, s.explicitFrom
                                ? "Remitente explícito inválido."
                                : "Ni smtp_from ni el usuario SMTP contienen un correo válido."};
    if (mode == "send" && !mailbox(s.to))
        throw LocalError{3, "Destinatario ausente o inválido."};
    if (mode == "send" && s.user.empty() && s.pass.empty())
        return;
    if (s.user.empty())
        throw LocalError{3, "Falta el usuario SMTP."};
    if (s.security == "none")
        throw LocalError{3, "Autenticación bloqueada sin cifrado."};
    if (s.user.find_first_of("\r\n") != string::npos)
        throw 3;
}
