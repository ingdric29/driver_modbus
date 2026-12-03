/* Capture errno immediately after libmodbus, before decoding/logging changes it. */
#ifndef AUTOMONITOR_MODBUS_READ_TRACE_H
#define AUTOMONITOR_MODBUS_READ_TRACE_H
#include <cerrno>
struct ModbusReadTrace {
    int error = 0, calls = 0, function = 0, address = 0, count = 0;
};
inline ModbusReadTrace &modbus_read_trace() {
    static thread_local ModbusReadTrace t;
    return t;
}
inline ModbusReadTrace &modbus_prefetch_trace() {
    static thread_local ModbusReadTrace t;
    return t;
}
inline int capture_modbus_read(int result, int function, int address, int count) {
    const int error = result < 0 ? errno : 0;
    auto &t = modbus_read_trace();
    t.error = error;
    ++t.calls;
    t.function = function;
    t.address = address;
    t.count = count;
    return result;
}
#endif
