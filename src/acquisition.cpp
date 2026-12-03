/*
 * Archivo: acquisition.cpp
 * Descripción: Planifica lecturas vencidas y precarga bloques compatibles.
 * Necesita: Arreglo de tags, períodos, estado compartido y transporte Modbus.
 * Retornos: Resultado de lectura/ciclo; la precarga no retorna datos directamente.
 */

#include "include/driver_services.h"
#include "include/runtime_control.h"
#include "include/driver_metrics.h"
#include "include/conversiones.h"
#include <algorithm>
#include <map>
#include "include/register_batch.h"
#include "include/monitor_state.h"
namespace {
/**
 * Calcula las palabras requeridas por la interpretación del tag.
 * Parámetros: const cls_equipos &tag
 * Retorno: Número de registros; usa cuatro para longle64 y dos para tipos de 32 bits.
 */
int requested_registers(const cls_equipos &tag) {
    if (tag.interpretacion == "longle64")
        return 4;
    if (tag.interpretacion.compare(0, 7, "float32") == 0 || tag.interpretacion == "longle" ||
        tag.interpretacion == "longbe")
        return 2;
    return std::max(1, std::min(tag.cantidad1, 20));
}
/**
 * Precarga rangos compatibles de tags vencidos no suspendidos.
 * Parámetros: cls_equipos *tags, int count
 * Retorno: Ninguno (void).
 * Efectos: Realiza I/O Modbus y prepara la caché del ciclo.
 */
void prefetch_due_tags(cls_equipos *tags, int count) {
    std::map<std::string, std::vector<int>> due;
    const auto now = PeriodicDeadline::Clock::now();
    static thread_local std::map<std::string, PeriodicDeadline::Time> bulk_retry;
    for (int i = 0; i < count; ++i) {
        auto &tag = tags[i];
        std::lock_guard<std::recursive_mutex> state(*tag.state_mutex);
        if (!tag.read_deadline.due(now) || !tag.read_recovery.ready(now) ||
            !tag.read_recovery.healthy() || *tag.pcontador_errores > tag.cuenta_errores_maximo ||
            (tag.protocolo != "MBTCP" && tag.protocolo != "MBSERIAL") ||
            (tag.funcion != "hr" && tag.funcion != "rr"))
            continue;
        std::string endpoint = tag.protocolo == "MBTCP"
                                   ? tag.direccion_ip + ":" + std::to_string(tag.puerto)
                                   : tag.interface1 + ":" + std::to_string(tag.velocidad) + ":" +
                                         tag.paridad + ":" + std::to_string(tag.numerodebits) +
                                         ":" + std::to_string(tag.bitsparada);
        due[endpoint + ":" + std::to_string(tag.direccion_esclavo) + ":" + tag.funcion].push_back(
            i);
    }
    for (const auto &group : due) {
        if (bulk_retry[group.first] > now || group.second.size() < 2)
            continue;
        const auto &tag = tags[group.second.front()];
        std::vector<RegisterRange> ranges;
        for (int i : group.second)
            ranges.push_back({tags[i].registro, requested_registers(tags[i])});
        // Only optimize if merging actually reduces the number of transactions.
        if (merge_register_ranges(ranges).size() >= ranges.size())
            continue;
        auto lease = tag.protocolo == "MBTCP"
                         ? ModbusLease::tcp(tag.direccion_ip, tag.puerto)
                         : ModbusLease::rtu(tag.interface1, tag.velocidad,
                                            tag.paridad.empty() ? 'N' : tag.paridad[0],
                                            tag.numerodebits, tag.bitsparada);
        const int connected = lease.connect(G_modbus_timeout);
        const int connection_error = connected < 0 ? errno : 0;
        if (connection_error == EAGAIN)
            continue;
        const bool complete =
            connected == 0 &&
            prefetch_registers(lease, tag.direccion_esclavo, tag.funcion == "hr" ? 3 : 4, ranges);
        if (!complete) {
            const auto trace = connected < 0 ? ModbusReadTrace{} : modbus_prefetch_trace();
            const int error = connected < 0 ? connection_error : trace.error;
            std::ostringstream diagnostic;
            diagnostic << "WARN: Modbus PREFETCH group=" << monitor::quote(group.first)
                       << " operation=" << (connected < 0 ? "connect" : "read")
                       << " errno=" << error
                       << " exception=" << (modbus_exception(error) ? error - MODBUS_ENOBASE : 0)
                       << " error_text=" << monitor::quote(modbus_strerror(error))
                       << " range_start=" << trace.address << " count=" << trace.count
                       << " calls=" << trace.calls << " timeout_us=" << G_modbus_timeout
                       << " fallback=individual bulk_retry_s=30";
            logger_main.registrarError(diagnostic.str());
            // Leave time for individual reads to identify an invalid tag. No bulk retry storm.
            bulk_retry[group.first] = PeriodicDeadline::Clock::now() + std::chrono::seconds(30);
        }
    }
}
} // namespace

/**
 * Recorre tags vencidos y avanza sus plazos de lectura.
 * Parámetros: cls_equipos *equipo, int arge_cantidad
 * Retorno: Resultado final del recorrido; -1 si no hubo lectura final o ante excepción.
 */
int ordenlecturaequipos(cls_equipos *equipo, int arge_cantidad) {
    RegisterCycle cycle;
    prefetch_due_tags(equipo, arge_cantidad);
    /* ORDENES DE LECTURAS DE LOS DISPOSITIVOS SEGUN TABLECOM*/
    int resultado = -1;
    try {
        std::vector<std::pair<PeriodicDeadline::Time, int>> due;
        const auto scheduled = PeriodicDeadline::Clock::now();
        for (int i = 0; i < arge_cantidad; ++i) {
            auto &tag = equipo[i];
            std::lock_guard<std::recursive_mutex> state(*tag.state_mutex);
            const bool modbus = tag.protocolo == "MBTCP" || tag.protocolo == "MBSERIAL";
            if (tag.read_deadline.due(scheduled) && (!modbus || tag.read_recovery.ready(scheduled)))
                due.push_back({tag.read_deadline.next(), i});
        }
        // Oldest acquisition first: a deferred tag precedes a failed tag's next probe.
        std::sort(due.begin(), due.end());
        for (const auto &entry : due) {
            if (!driver_running())
                break;
            auto &tag = equipo[entry.second];
            std::lock_guard<std::recursive_mutex> state(*tag.state_mutex);
            resultado = tag.leer();
            if (tag.protocolo == "MBTCP" || tag.protocolo == "MBSERIAL")
                tag.read_recovery.finish(resultado, tag.read_period(), tag.read_deadline);
            else
                tag.read_deadline.advance(tag.periodo);
        }
        GLOBAL_estado_primera_ejecucion_programa = 3;
        return resultado;
    } catch (...) {
        imprimir_mensaje("falla ordenlecturaequipos");

        std::string mensajeError = std::string("DEBUG: ordenlecturaequipos fail!") +
                                   " | File: " + __FILE__ + " | Function: " + __FUNCTION__ +
                                   " | Line: " + std::to_string(__LINE__);

        logger_main.registrarError(mensajeError);
        return -1;
    }
}
//Correccion: Se habilita y deshabilita la escritura en la base de datos en base a un error de comunicacion.
//Fecha de Correccion: 30/10/24
/**
 * Repite la adquisición hasta la parada o ausencia de equipos.
 * Parámetros: cls_equipos *equipo, int arge_cantidad
 * Retorno: 1 al finalizar; 2 si captura una excepción.
 */
int ordenlecturaequiposciclico(cls_equipos *equipo, int arge_cantidad) {
    bool iniciado = false;

    try {
        while (driver_running()) {
            if (arge_cantidad == 0) {

                break;
            };
            ordenlecturaequipos(equipo, arge_cantidad);
            iniciado = true;

            auto wake = PeriodicDeadline::Clock::now() + std::chrono::milliseconds(200);
            for (int tag = 0; tag < arge_cantidad; ++tag) {
                std::lock_guard<std::recursive_mutex> state(*equipo[tag].state_mutex);
                auto next = equipo[tag].read_deadline.next();
                if (equipo[tag].protocolo == "MBTCP" || equipo[tag].protocolo == "MBSERIAL")
                    next = std::max(next, equipo[tag].read_recovery.next());
                wake = std::min(wake, next);
            }
            wait_driver_until(wake);
        }
        if (iniciado) {
            cout << "[ ESTADO ] Adquisicion detenida: " << equipo[0].protocolo << endl;
        };
        return 1;
    } catch (...) {

        cout << "[ ERROR ] Fallo en la adquisicion ciclica." << endl;

        std::string mensajeError = std::string("DEBUG: ordenlecturaequiposciclico fail!") +
                                   " | File: " + __FILE__ + " | Function: " + __FUNCTION__ +
                                   " | Line: " + std::to_string(__LINE__);

        logger_main.registrarError(mensajeError);
        return 2;
    }
}
