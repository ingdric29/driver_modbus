#include "mail.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <unistd.h>

namespace {
using std::cout;
struct Topic {
    const char *key, *title, *text;
};

const char overview[] = R"(  ./automonitor-mailcheck [operación] [opciones]
  Sin argumentos abre el menú. Pulsa H para consultar la ayuda.
  OPERACIONES · Elige una
  --menu          Abrir el menú interactivo.
  --show-config   Revisar los parámetros con las credenciales ocultas.
  --check         Probar DNS, TCP, TLS y SMTP sin usar credenciales.
  --auth          Validar la cuenta sin enviar correo.
  --full          Autenticar y mostrar el diagnóstico ampliado sin envío.
  --send          Enviar un mensaje real a la dirección indicada con --to.

  OPCIONES FRECUENTES
  --config ARCHIVO  Leer otra configuración. --manual omite el archivo.
  --server HOST     Elegir servidor. --port y --security ajustan la conexión.
  --user CUENTA     Indicar usuario. --ask-pass pide la clave sin mostrarla.
  --verbose         Ver comprobaciones, causas y tiempos.
  --export          Guardar en log/ como Markdown o con --format json.
  --version         Consultar las versiones de MailCheck, libcurl y TLS.

  ./automonitor-mailcheck --help errors
  --help TEMA   config, auth, send, network, export, examples, errors, security
  --help all    Ver el manual completo.)";

const Topic topics[] = {
    {"config", "Configuración y menú",
     R"(  --menu              Abre el menú. Sin argumentos se abre automáticamente.
  --show-config       Muestra el servidor y el estado de las credenciales.
  --config ARCHIVO    Lee otro INI en lugar del configdb.cfg junto a bin/.
  --manual            Omite el INI. No se combina con --config.
  --server HOST|URL   Sin --config omite el archivo predeterminado.
                      Admite nombre, IPv4 o IPv6 entre corchetes.
  --port N            Puerto de 1 a 65535.
  --security MODO     tls (implícito), starttls (negociado) o none (sin TLS).

  Un host nuevo sin esquema usa TLS/465. smtps:// usa 465 por defecto.
  smtp:// usa STARTTLS y puerto 25 por defecto. Para 587 indica el puerto.
  ./automonitor-mailcheck --check --server smtp://smtp.example.org:587

  El INI aporta smtp_servidor, smtp_usuario, smtp_pass y smtp_from.
  Se lee la última sección en orden alfabético. Los cambios son temporales.
  En el menú usa 1 para consultar, 2 para editar y 0 para salir.
  Enter conserva el campo durante la edición. En usuario, - quita la cuenta.)"},
    {"auth", "Autenticación",
     R"(  --auth            Comprueba el inicio de sesión sin enviar mensajes.
  --full            También muestra los detalles de la conexión.
  --user CUENTA     Sustituye el usuario de acceso.
  --ask-pass        Pide una contraseña temporal con la entrada oculta.
                    Requiere usuario y terminal interactiva.
  --verbose         Amplía los resultados. En el menú usa 8 para revisar
                    la última prueba sin repetir la autenticación.

  ./automonitor-mailcheck --show-config
  ./automonitor-mailcheck --auth --ask-pass

  Verifica primero el servidor. Algunos proveedores exigen una contraseña
  de aplicación. MailCheck no implementa OAuth 2.0.
  SMTP 235 confirma el acceso. Un 535 indica rechazo sin precisar la causa.
  Para distinguir un fallo temporal consulta --help errors.)"},
    {"send", "Envío de prueba",
     R"(  --send           Envía un mensaje real de prueba. No pide confirmación
                   adicional en la línea de comandos.
  --from CORREO    Remitente explícito. Debe ser una dirección válida.
                   Sin --from se usa smtp_from. Si falta o no es un correo,
                   se usa el usuario SMTP si es una dirección válida.
  --to CORREO      Un destinatario obligatorio, exclusivo de --send.

  Usa direcciones simples sin nombres visibles. Sustituye el ejemplo por
  un buzón controlado. La opción 6 del menú requiere confirmar con s.
  ./automonitor-mailcheck --send --to prueba@example.org

  Sin usuario ni clave se puede probar un relé autorizado sin autenticación.
  SMTP 250 al terminar DATA indica aceptación. Comprueba la recepción aparte.
  Si falta la confirmación final, revisa el buzón antes de repetir el envío.)"},
    {"network", "Conectividad y tiempos",
     R"(  --check          Comprueba la conexión y el saludo sin usar credenciales.
  --ports LISTA    Compara en paralelo hasta cinco puertos distintos.
                   465 usa TLS implícito y los demás STARTTLS.
                   Incompatible con --port y --security.
  --timeout N      Límite por intento en segundos (1 a 30, por defecto 6).
  --repeat N       Rondas de conexión (1 a 100, por defecto 1).
  --interval N     Pausa en segundos entre rondas (1 a 3600, por defecto 1).
                   Requiere --repeat.

  --ports, --repeat y --interval solo se usan en pruebas de conectividad.
  ./automonitor-mailcheck --check --ports 465,587 --repeat 3 --interval 5

  --verbose muestra las capacidades EHLO y los tiempos acumulados de
  DNS, TCP y TLS en milisegundos. No sumes los tiempos de las fases.
  Para TLS implícito en otro puerto usa --port 8465 --security tls.)"},
    {"export", "Informes y resultados",
     R"(  --export [ARCHIVO]   Guarda el diagnóstico de la operación solicitada.
                       Sin operación ejecuta una prueba de conexión.
  --format md|json     Requiere --export. Sin formato se usa la extensión
                       del archivo o Markdown por defecto.

  ./automonitor-mailcheck --check --export
  ./automonitor-mailcheck --check --export red.json --format json

  Sin nombre se genera uno con fecha, hora y proceso. Usa nombres simples
  con extensión .md o .json. No se sobrescriben informes existentes.
  El destino es log/ junto a bin/, incluso al usar --config externo.
  En el menú, 8 muestra el detalle y 9 exporta sin repetir la prueba.
  Elige md o json. Revisa los nombres de equipo y servidor antes de compartir.
  Un error de exportación puede ocurrir después de un envío correcto.)"},
    {"examples", "Ejemplos de uso", R"(  Revisar la instalación sin conectar
  ./automonitor-mailcheck --version
  ./automonitor-mailcheck --show-config
  ./automonitor-mailcheck --menu --config /ruta/configdb.cfg

  Comparar puertos y guardar un informe sin autenticar
  ./automonitor-mailcheck --check --ports 465,587 --export --format json

  Buscar cortes intermitentes sin enviar correos
  ./automonitor-mailcheck --check --repeat 10 --interval 5 --timeout 10

  Probar una clave temporal y consultar el diagnóstico ampliado
  ./automonitor-mailcheck --auth --ask-pass --verbose

  Probar otro servidor sin leer credenciales almacenadas
  ./automonitor-mailcheck --check --server smtps://smtp.example.org:465

  Enviar un correo real (sustituye la dirección de ejemplo)
  ./automonitor-mailcheck --send --to prueba@example.org)"},
    {"errors", "Códigos de salida y respuestas SMTP", R"(  Ejemplo: codigo=7 curl=67 smtp=535
  MailCheck clasifica el fallo como autenticación. libcurl indica que
  se denegó el acceso. El servidor SMTP rechazó las credenciales.

  MAILCHECK · Consulta echo $? justo después de la ejecución directa.
  En el menú, salir normalmente devuelve 0 aunque una prueba haya fallado.
   0  Operación satisfactoria       7  Autenticación fallida o sin confirmar
   1  Error interno                 8  Fallo del remitente
   2  Argumentos incorrectos        9  Fallo del destinatario
   3  Configuración inválida       10  Envío rechazado o sin confirmar
   4  Resolución DNS fallida       11  Tiempo de espera agotado
   5  Conexión o protocolo         12  No se pudo exportar
   6  Seguridad TLS                13  Resultados distintos entre intentos

  LIBCURL · Transporte
   0  Transferencia correcta        6  No se pudo resolver el servidor
   7  Conexión fallida             28  Tiempo de espera agotado
  35  Fallo al negociar TLS        60  Certificado no verificado
  67  Inicio de sesión denegado    77  Error al leer el archivo de CA

  SMTP · Interpreta la respuesta según la etapa del diálogo.
    0  No se registró respuesta SMTP. No es un código del servidor.
  220  Servicio listo o preparado para iniciar TLS.
  221  Cierre de la conexión.
  235  Autenticación correcta.
  250  Operación aceptada. Solo tras DATA confirma aceptación del mensaje.
  251  El servidor reenviará el mensaje a otra dirección.
  334  El servidor solicita continuar la autenticación.
  354  El servidor espera el contenido del mensaje.
  421  Servicio no disponible. Se cierra la conexión.
  450  Buzón temporalmente no disponible.
  451  Fallo temporal al procesar la solicitud.
  452  Recursos o almacenamiento insuficientes.
  454  Fallo temporal de autenticación o TLS según la etapa.
  500  Comando no reconocido o sintaxis incorrecta.
  501  Parámetros incorrectos.
  502  Comando no implementado.
  503  Secuencia de comandos incorrecta.
  504  Parámetro o mecanismo no admitido.
  530  Se requiere autenticación o una condición previa como STARTTLS.
  534  Mecanismo de autenticación insuficiente o restringido.
  535  Autenticación rechazada. Verifica usuario, clave y permisos.
  538  Se requiere cifrado para el mecanismo de autenticación.
  550  Acción denegada. Comprueba dirección, buzón y permisos.
  551  Usuario no local. Verifica la dirección de destino.
  552  Se superó un límite de tamaño o almacenamiento.
  553  Dirección de buzón no admitida.
  554  Transacción fallida o servicio rechazado.

  CÓDIGOS EXTENDIDOS · Solo si el servidor los proporciona.
  4.7.0  Fallo temporal de seguridad o política.
  5.1.1  Dirección de buzón de destino inexistente.
  5.2.2  Buzón lleno. 4.2.2 indica la variante temporal.
  5.7.1  Operación no autorizada.
  5.7.8  Credenciales de autenticación inválidas.
  5.7.9  Mecanismo de autenticación demasiado débil.

  Los códigos 4xx suelen ser temporales. Ante un 5xx revisa la causa
  antes de reintentar. Un 535 por sí solo no identifica la clave errónea.)"},
    {"security", "Seguridad", R"(  [!] Verifica el servidor antes de introducir credenciales.
  [!] Nunca incluyas la contraseña en la URL o en los argumentos.
  [!] Solo --send o la opción 6 confirmada envían un correo real.

  Cambiar servidor, puerto, modo de seguridad o usuario descarta la clave
  cargada. --ask-pass permite probar otra sin modificar configdb.cfg.
  Los argumentos --user, --from y --to pueden verse en la lista de procesos.
  Usa el menú si prefieres introducir esos campos en la terminal.

  TLS verifica la identidad del servidor. Revisa reloj, nombre y autoridades
  de confianza si falla. No se permite autenticar con --security none.
  Los informes omiten las respuestas libres y pueden incluir nombres de red.
  La ayuda funciona sin configuración y no realiza conexiones.)"}};
} // namespace

static bool renderHelp(const string &key, std::ostream &out) {
    const char *term = getenv("TERM");
    bool color = isatty(STDOUT_FILENO) && term && string(term) != "dumb" && !getenv("NO_COLOR");
    auto print = [&](const char *title, const char *body) {
        if (color)
            out << "\033[1;36m";
        out << "  AUTOMONITOR   /   MailCheck 1.0.0   /   " << title << "\n";
        if (color)
            out << "\033[0m";
        out << "  ------------------------------------------------------------\n";
        std::istringstream lines(body);
        string line;
        while (std::getline(lines, line)) {
            bool flag = line.find("  --") == 0, warning = line.find("  [!]") == 0;
            if (color && (flag || warning))
                out << (warning ? "\033[33m" : "\033[32m");
            out << line;
            if (color && (flag || warning))
                out << "\033[0m";
            out << "\n";
        }
    };
    bool all = key == "all";
    if (key.empty() || all)
        print("Guía rápida", overview);
    for (auto &t : topics)
        if (all || key == t.key) {
            if (all)
                out << "\n";
            print(t.title, t.text);
            if (!all)
                return true;
        }
    return all || key.empty();
}

bool showHelp(const string &key) { return renderHelp(key, cout); }

// Only the interactive submenu pauses. CLI output remains pipe-friendly.
void helpMenu() {
    while (std::cin) {
        cout << "\n  MAILCHECK   /   AYUDA\n  -----------------------------------------------\n";
        int n = 1;
        for (auto &topic : topics)
            cout << "    [" << n++ << "]  " << topic.title << "  (" << topic.key << ")\n";
        cout << "    [9]  Manual completo  (all)\n    [0]  Volver al menú principal\n\n  Número o "
                "tema: "
             << std::flush;
        string key;
        if (!std::getline(std::cin, key) || key.empty() || key == "0")
            return;
        if (key == "9")
            key = "all";
        else if (key.size() == 1 && key[0] >= '1' &&
                 key[0] < '1' + int(sizeof(topics) / sizeof(*topics)))
            key = topics[key[0] - '1'].key;
        std::ostringstream page;
        if (!renderHelp(key, page)) {
            cout << "  Tema desconocido. Elige un número del 0 al 9.\n";
            continue;
        }
        std::istringstream lines(page.str());
        string line, answer;
        int count = 0;
        while (std::getline(lines, line)) {
            cout << line << "\n";
            if (++count == 19 && lines.peek() != EOF) {
                cout << "  Enter para continuar o 0 para volver a la ayuda: " << std::flush;
                if (!std::getline(std::cin, answer))
                    return;
                if (answer == "0")
                    break;
                count = 0;
            }
        }
        if (lines.eof()) {
            cout << "  Enter para volver a la ayuda: " << std::flush;
            if (!std::getline(std::cin, answer))
                return;
        }
    }
}
