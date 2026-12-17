#include <algorithm>
#include "mail.hpp"
#include <iostream>
#include <thread>
#include <future>
#include <sstream>
#include <set>
#include <map>
#include <unistd.h>
using namespace std;
static const char help[] = R"(AutoMonitor MailCheck 1.0.0
--menu | --show-config | --check | --auth | --send | --full (autenticación sin envío)
--config ARCHIVO | --manual   --server HOST|URL   --port N   --security tls|starttls|none
--user USUARIO --ask-pass --from CORREO --to CORREO --timeout 1..30
--check [--ports 465,587] [--repeat 1..100 --interval 1..3600]
--verbose --export [nombre.md|nombre.json] --format md|json --version --help
Sin argumentos abre el menú. Solo --send envía. Exporta en log/.)";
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
    validate(s, mode);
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
    cout << "Servidor " << s.host << " Puerto " << s.port << " Seguridad " << s.security
         << "\nUsuario " << (s.user.empty() ? "ausente" : "***") << " Clave "
         << (s.pass.empty() ? "ausente" : "configurada") << " Remitente "
         << (s.from.empty() ? "ausente" : "***") << "\n";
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
    if (!from.empty())
        t.from = from;
    validate(t, "check");
    if (!t.user.empty() && prompt("¿Cambiar contraseña temporal? [s/N]") == "s")
        password(t);
    s = t;
}
static const char *error(int code) {
    return code == 12  ? "No se pudo exportar. Revise el nombre, permisos y archivos existentes."
           : code == 3 ? "Revise servidor, TLS, usuario, clave, remitente y destinatario."
           : code == 2 ? "Argumentos incorrectos. Consulte --help."
                       : "Error interno.";
}
static int menu(Settings s, Options o) {
    Report last;
    while (cin) {
        show(s);
        cout << "1 Configuración  2 Editar en memoria  3 Conectividad  4 Comparar puertos\n5 "
                "Autenticar  6 Enviar prueba  7 Completo sin envío  8 Último resultado  9 Exportar "
                " 0 Salir\n";
        try {
            string v = prompt("Opción");
            if (v == "0")
                break;
            if (v == "1") {
                show(s);
                continue;
            }
            if (v == "2") {
                edit(s);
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
            if (v != "3" && v != "5" && v != "6" && v != "7")
                throw 2;
            last = run(s, v == "3" ? "check" : v == "5" ? "auth" : v == "6" ? "send" : "full", o);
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
            throw 2;
        if (key == "help") {
            cout << help << "\n";
            return 0;
        }
        if (key == "version") {
            cout << "MailCheck 1.0.0 " << curl_version() << "\n";
            return 0;
        }
        if (actions.count(key)) {
            if (!mode.empty())
                throw 2;
            mode = key;
        } else if (values.count(key) ||
                   (key == "export" && i + 1 < argc && string(argv[i + 1]).find("--") != 0)) {
            if (++i >= argc || string(argv[i]).find("--") == 0)
                throw 2;
            args[key] = argv[i];
            continue;
        } else if (key != "manual" && key != "ask-pass" && key != "verbose" && key != "export")
            throw 2;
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
        throw 2;
    Options o;
    o.ask = has("ask-pass");
    o.verbose = has("verbose");
    o.exporting = has("export");
    if (has("export"))
        o.file = args["export"];
    if (has("format")) {
        o.format = args["format"];
        if (o.format != "json" && o.format != "md")
            throw 2;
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
    if (has("from"))
        s.from = args["from"];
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
    if (curl_global_init(CURL_GLOBAL_DEFAULT))
        return 1;
    int status = 1;
    try {
        status = cli(argc, argv);
    } catch (int e) {
        status = e;
        cerr << error(e) << "\n";
    } catch (...) {
        cerr << error(1) << "\n";
    }
    curl_global_cleanup();
    return status;
}
