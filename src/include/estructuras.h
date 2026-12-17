/*
 * Archivo: estructuras.h
 * Descripción: Define estructuras para muestras, perfiles SQL y notificaciones.
 * Necesita: Valores de sus campos suministrados por la aplicación.
 * Retornos: Estructuras de datos; sin operaciones de entrada/salida por sí mismas.
 */

#ifndef ESTRUCTURAS

#define ESTRUCTURAS

#include <vector>
#include <atomic>
#include <memory>
#include "cls_equipos.h"
#include "string"
#include "time.h"

struct stres {
    double valorfloat;
    string valorstr;
    string unidad;
    time_t time_fechatiempo;
    int indice;
    cls_equipos *puntero_equipo;
};

struct stdatabase {
    string direccion;
    int puerto;
    string nombre;
    string usuario;
    string clave;
};

// estructuras y variables para enviar correos

struct upload_status {
    size_t lines_read;
    std::vector<std::string> *payload;
    size_t line_offset;
};

struct storigen {
    std::string from;
    std::string username;
    std::string password;
    std::string smtp;
    std::string ca_file;
    long connect_seconds = 10;
    long timeout_seconds = 30;
    long ttl = 900;
    std::vector<long> schedule{0, 30, 120, 300, 600};
};

struct stdestino {
    std::shared_ptr<std::atomic<bool>> restored;
    std::string event_date;
    bool recovery = false;
    std::string context; // Alarm/directory identifiers, never credentials.
    std::string to;
    std::string cc;
    std::string asunto;
    std::string cuerpo;
    std::string cuerpo1;
    std::string cuerpo2;
    std::string cuerpo3;
    std::string cuerpo4;
    std::string cuerpo5;
    std::string cuerpo6;
    std::string cuerpo7;
};

struct stdelim {
    std::string tag;
    std::string valor;
    std::string delim1;
    std::string delim2;
};

#endif
