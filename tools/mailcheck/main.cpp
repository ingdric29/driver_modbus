#include <algorithm>
#include <cstdlib>
#include "mail.hpp"
#include <iostream>
#include <thread>
#include <future>
#include <sstream>
#include <set>
#include <map>
#include <unistd.h>
using namespace std;
struct Options {
    vector<int> ports;
    int repeat = 1, interval = 1;
    bool verbose = false, ask = false, exporting = false;
    string file, format;
};
static string prompt(string label) {
    cout << label << ": " << flush;
    string v;
    if (!getline(cin, v))
        throw 2;
    return v;
}
static vector<int> ports(string list) {
    if (list.empty() || list.back() == ',')
        throw 2;
    vector<int> out;
    istringstream in(list);
    string v;
    while (getline(in, v, ',')) {
        int n = number(v, 1, 65535);
        if (out.size() == 5 || count(out.begin(), out.end(), n))
            throw 2;
        out.push_back(n);
    }
    return out;
}
static Report run(Settings s, string mode, const Options &o) {
    if (mode != "check" && (!o.ports.empty() || o.repeat != 1))
        throw 2;
    // Resolve on the per-attempt copy, after all menu and CLI overrides.
    const bool fallback = mode == "send" && useUserAsSender(s);
    if (fallback)
        s.from = s.user;
    validate(s, mode);
    if (fallback)
        cout << "[ AVISO ] smtp_from no contiene un correo válido.\n"
                "Se usará el usuario SMTP como remitente de esta prueba.\n"
             << flush;
    if (mode != "check" && o.ask && s.user.empty())
        throw 3;
    if (mode != "check" && (o.ask || (!s.user.empty() && s.pass.empty())))
        password(s);
    Report report;
    report.host = s.host;
    report.mode = mode;
    auto targets = o.ports.empty() ? vector<int>{s.port} : o.ports;
    for (int i = 0; i < o.repeat; i++) {
        if (i)
            this_thread::sleep_for(chrono::seconds(o.interval));
        vector<future<Result>> tasks;
        for (auto port : targets) {
            Settings current = s;
            if (mode == "check") {
                current.pass.clear();
                current.user.clear();
            }
            if (!o.ports.empty()) {
                current.port = port;
                current.security = port == 465 ? "tls" : "starttls";
            }
            tasks.push_back(async(launch::async, probe, current, mode));
        }
        for (auto &t : tasks)
            report.rows.push_back(t.get());
    }
    report.status = report.rows.front().code;
    for (auto &r : report.rows)
        if (r.code != report.status)
            report.status = 13;
    display(report, o.verbose || mode == "full");
    if (o.exporting)
        save(report, o.file, o.format);
    return report;
}
static void show(const Settings &s) {
    cout << "\n  Servidor     " << s.host << "\n  Puerto       " << s.port << "\n  Seguridad    "
         << s.security << "\n  Usuario      " << (s.user.empty() ? "Ausente" : "***")
         << "\n  Contraseña   " << (s.pass.empty() ? "Ausente" : "Configurada")
         << "\n  Remitente    "
         << (useUserAsSender(s) ? "Usuario SMTP (alternativo)"
             : s.from.empty()   ? "Ausente"
                                : "***")
         << "\n";
}
static void edit(Settings &s) {
    Settings t = s;
    auto host = prompt("Servidor o URL (Enter conserva cada valor)");
    if (!host.empty())
        endpoint(t, host);
    auto port = prompt("Puerto");
    if (!port.empty())
        t.port = number(port, 1, 65535);
    auto sec = prompt("tls/starttls/none");
    if (!sec.empty())
        t.security = sec;
    if (t.port != s.port || t.security != s.security)
        t.pass.clear();
    auto u = prompt("Usuario (- elimina autenticación)");
    if (!u.empty())
        identity(t, u == "-" ? "" : u);
    auto from = prompt("Remitente");
    if (!from.empty()) {
        t.from = from;
        t.explicitFrom = true;
    }
    validate(t, "check");
    if (!t.user.empty() && prompt("¿Cambiar contraseña temporal? [s/N]") == "s")
        password(t);
    s = t;
}
static string error(int code, const char *reason = nullptr) {
    const char *title = code == 12  ? "Error de exportación"
                        : code == 3 ? "Configuración inválida"
                        : code == 2 ? "Argumentos incorrectos"
                                    : "Error interno";
    const char *advice = code == 12  ? "Revise log/ y los permisos antes de repetir la operación."
                         : code == 3 ? "Revise la configuración y los campos requeridos."
                         : code == 2 ? "Consulte --help."
                                     : "Compruebe la instalación de libcurl.";
    return string("[ ERROR ] ") + title + " (" + to_string(code) + ")\n" +
           (reason ? string(reason) + "\n" : "") + "Recomendación: " + advice;
}
static void menuHeader(const Settings &s) {
    const char *term = getenv("TERM");
    bool color = isatty(STDOUT_FILENO) && term && string(term) != "dumb" && !getenv("NO_COLOR");
    const char *accent = color ? "\033[1;36m" : "";
    const char *reset = color ? "\033[0m" : "";
    auto section = [&](const char *title) { cout << "\n  " << accent << title << reset << "\n"; };
    auto item = [&](int key, const char *label) {
        cout << "    " << accent << "[" << key << "]" << reset << "  " << label << "\n";
    };
    cout << "\n  " << accent << "AUTOMONITOR   /   MailCheck 1.0.0" << reset
         << "\n  ------------------------------------------------------\n"
         << "  Servidor    " << (s.host.empty() ? "Sin configurar" : s.host) << "\n"
         << "  Puerto      " << s.port << "  |  "
         << (s.security == "tls"        ? "TLS implícito"
             : s.security == "starttls" ? "STARTTLS"
                                        : "Sin cifrado")
         << "  |  " << s.timeout << " s\n";
    section("CONFIGURACIÓN");
    item(1, "Ver configuración SMTP");
    item(2, "Editar solo para esta sesión");
    section("DIAGNÓSTICO");
    item(3, "Comprobar conexión");
    item(4, "Comparar puertos");
    item(5, "Validar credenciales");
    item(6, "Enviar correo de prueba");
    item(7, "Diagnóstico completo sin envío");
    section("RESULTADOS");
    item(8, "Ver último resultado");
    item(9, "Exportar informe (MD / JSON)");
    cout << "\n    " << accent << "[H]" << reset << "  Ayuda\n";
    item(0, "Salir");
}
static int menu(Settings s, Options o) {
    Report last;
    bool redraw = true;
    while (cin) {
        if (redraw)
            menuHeader(s);
        try {
            string v = prompt(redraw ? "  Elige una opción"
                                     : "\n  Opción [0-9/H] o Enter para ver el menú");
            if (v == "H" || v == "h") {
                helpMenu();
                redraw = true;
                continue;
            }
            redraw = v.empty();
            if (redraw)
                continue;
            if (v == "0")
                break;
            if (v == "1") {
                show(s);
                continue;
            }
            if (v == "2") {
                edit(s);
                redraw = true;
                continue;
            }
            if (v == "8" || v == "9") {
                if (last.rows.empty())
                    cout << "Sin resultados\n";
                else if (v == "8")
                    display(last, true);
                else
                    save(last, "", prompt("Formato md/json"));
                continue;
            }
            if (v == "4") {
                auto multi = o;
                multi.ports = ports(prompt("Puertos separados por coma"));
                last = run(s, "check", multi);
                continue;
            }
            if (v == "6") {
                s.to = prompt("Destinatario");
                if (prompt("¿Enviar correo de prueba? [s/N]") != "s")
                    continue;
            }
            if (v != "3" && v != "5" && v != "6" && v != "7") {
                cerr << "Opción inválida. Elige del 0 al 9 o H para ayuda.\n";
                continue;
            }
            last = run(s, v == "3" ? "check" : v == "5" ? "auth" : v == "6" ? "send" : "full", o);
        } catch (LocalError e) {
            cerr << error(e.code, e.reason) << endl;
        } catch (int e) {
            cerr << error(e) << "\n";
        }
    }
    return 0;
}
static int cli(int argc, char **argv) {
    map<string, string> args;
    string mode;
    const set<string> actions = {"check", "auth", "full", "send", "show-config", "menu"};
    const set<string> values = {"config", "server",  "port",  "security", "user",   "from",
                                "to",     "timeout", "ports", "interval", "repeat", "format"};
    for (int i = 1; i < argc; i++) {
        string key = argv[i];
        if (key.find("--") != 0)
            throw 2;
        key.erase(0, 2);
        if (args.count(key))
            throw LocalError{2, "Opción repetida."};
        if (key == "help") {
            if (argc > i + 2 || !showHelp(i + 1 < argc ? argv[i + 1] : ""))
                throw LocalError{2, "Tema de ayuda inválido. Use --help all para ver el manual."};
            return 0;
        }
        if (key == "version") {
            cout << "MailCheck 1.0.0 " << curl_version() << "\n";
            return 0;
        }
        if (actions.count(key)) {
            if (!mode.empty())
                throw LocalError{2, "Elija una sola operación."};
            mode = key;
        } else if (values.count(key) ||
                   (key == "export" && i + 1 < argc && string(argv[i + 1]).find("--") != 0)) {
            if (++i >= argc || string(argv[i]).find("--") == 0)
                throw LocalError{2, "Falta el valor de una opción."};
            args[key] = argv[i];
            continue;
        } else if (key != "manual" && key != "ask-pass" && key != "verbose" && key != "export")
            throw LocalError{2, "Opción desconocida."};
        args[key] = "";
    }
    auto has = [&](string k) { return args.count(k) > 0; };
    if (mode.empty())
        mode = argc == 1 || (has("manual") && !has("server")) ? "menu" : "check";
    if ((has("manual") && has("config")) || (has("interval") && !has("repeat")) ||
        (has("ports") && (has("port") || has("security"))) ||
        (mode != "check" && (has("ports") || has("repeat"))) || (has("format") && !has("export")) ||
        (has("export") && (mode == "menu" || mode == "show-config")) ||
        (has("to") && mode != "send") || (has("ask-pass") && mode == "check"))
        throw LocalError{2, "Combinación de argumentos incompatible."};
    Options o;
    o.ask = has("ask-pass");
    o.verbose = has("verbose");
    o.exporting = has("export");
    if (has("export"))
        o.file = args["export"];
    if (has("format")) {
        o.format = args["format"];
        if (o.format != "json" && o.format != "md")
            throw LocalError{2, "Formato inválido. Use md o json."};
    }
    if (has("repeat"))
        o.repeat = number(args["repeat"], 1, 100);
    if (has("interval"))
        o.interval = number(args["interval"], 1, 3600);
    if (has("ports"))
        o.ports = ports(args["ports"]);
    Settings s;
    string path = has("config") ? args["config"] : root() + "/configdb.cfg";
    if (!has("manual") && (has("config") || !has("server"))) {
        try {
            load(s, path);
        } catch (LocalError e) {
            if (mode != "menu" || has("config"))
                throw;
            cerr << error(e.code, e.reason) << endl;
        } catch (int) {
            if (mode != "menu" || has("config"))
                throw;
            cerr << "Sin configuración válida. Use opción 2.\n";
        }
    }
    if (has("server"))
        endpoint(s, args["server"]);
    if (has("port")) {
        int n = number(args["port"], 1, 65535);
        if (n != s.port)
            s.pass.clear();
        s.port = n;
    }
    if (has("security")) {
        if (s.security != args["security"])
            s.pass.clear();
        s.security = args["security"];
    }
    if (has("timeout"))
        s.timeout = number(args["timeout"], 1, 30);
    if (has("user"))
        identity(s, args["user"]);
    if (has("from")) {
        s.from = args["from"];
        s.explicitFrom = true;
    }
    if (has("to"))
        s.to = args["to"];
    if (mode == "menu")
        return menu(s, o);
    if (mode == "show-config") {
        validate(s, "check");
        show(s);
        return 0;
    }
    if (has("manual") && !has("server"))
        edit(s);
    return run(s, mode, o).status;
}
int main(int argc, char **argv) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT)) {
        cerr << error(1, "No se pudo inicializar libcurl.") << endl;
        return 1;
    }
    int status = 1;
    try {
        status = cli(argc, argv);
    } catch (LocalError e) {
        status = e.code;
        cerr << error(e.code, e.reason) << endl;
    } catch (int e) {
        status = e;
        cerr << error(e) << "\n";
    } catch (...) {
        cerr << error(1) << "\n";
    }
    curl_global_cleanup();
    return status;
}
