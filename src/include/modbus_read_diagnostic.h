/* Structured read errors; no sample, SQL or transport I/O in the formatter. */
#ifndef AUTOMONITOR_MODBUS_READ_DIAGNOSTIC_H
#define AUTOMONITOR_MODBUS_READ_DIAGNOSTIC_H
#include "cls_equipos.h"
#include "modbus_transport.h"
#include "modbus_read_trace.h"
#include "monitor_state.h"
#include <sstream>
inline std::string modbus_read_diagnostic(const cls_equipos &tag, int error,
                                          const std::string &operation, uint32_t timeout) {
    const auto &t = modbus_read_trace();
    const bool exception = modbus_exception(error);
    std::ostringstream out;
    out << "WARN: Modbus READ protocol=" << tag.protocolo << " errno=" << error
        << " exception=" << (exception ? error - MODBUS_ENOBASE : 0)
        << " error_text=" << monitor::quote(modbus_strerror(error))
        << " device=" << monitor::quote(tag.nombre) << " tag=" << monitor::quote(tag.tag)
        << " endpoint="
        << monitor::quote(tag.protocolo == "MBTCP"
                              ? tag.direccion_ip + ":" + std::to_string(tag.puerto)
                              : tag.interface1)
        << " slave=" << tag.direccion_esclavo << " register=" << tag.registro
        << " function=" << tag.funcion << " operation=" << operation << " calls=" << t.calls
        << " count=" << t.count << " timeout_us=" << timeout
        << " recovery=" << (exception ? "keep_link" : "reconnect");
    return out.str();
}
#endif
