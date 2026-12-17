/*
 * Archivo: cls_defalarmas.h
 * Descripción: Mantiene el estado y evalúa expresiones de alarmas.
 * Necesita: Definición de alarma, catálogo de equipos y muestras disponibles.
 * Retornos: Estados de evaluación y datos de expresiones; ver contratos de los métodos.
 */

#ifndef CLS_DEFALARMAS
#define CLS_DEFALARMAS

#include <set>
#include <atomic>
#include <memory>
#include "cls_equipos.h"
#include "cls_cmd.h"

#include "globales.h"
#include <time.h>
#include <string>

using namespace std;

struct stres;

class cls_defalarmas {
  public:
    int id;
    string clsdispositivo;
    string clstag;
    string clsvalorAlarma;
    string clsorigen;
    string clsregistro;
    string expresionactivar;
    string expresiondesactivar;
    string expresionactivar_numerica;
    string expresiondesactivar_numerica;
    string descripcion;
    string accionactivar;
    string acciondesactivar;
    bool habilitar;
    bool activa;
    bool reconocida;
    bool ejecutado_activar_cmd;
    bool ejecutado_desactivar_cmd;
    // Destinos ya aceptados cuando faltan otros registros del directorio.
    std::set<int> submitted_mail;
    bool pending_activation = false;
    bool ejecutado_activar_email;
    std::shared_ptr<std::atomic<bool>> restored;
    bool ejecutado_desactivar_email;
    bool ejecutado_activar_bd;
    bool ejecutado_desactivar_bd;
    bool ejecutado_activar_sms;
    bool ejecutado_desactivar_sms;
    bool ejecutado_activar;
    bool ejecutado_desactivar;
    int contador_de_acciones_activar;    // cuenta el numero de acciones realizadas
    int contador_de_acciones_desactivar; // cuenta el numero de acciones realizadas
    int contador_de_acciones_max;        //maximo numero de acciones realizadas
    cls_equipos *clsequipo_mbtcp = nullptr;
    int clscantidad_equipo_mbtcp = 0;
    cls_equipos *clsequipo_mbserial = nullptr;
    int clscantidad_equipo_mbserial = 0;
    cls_equipos *clsequipo_rs232 = nullptr;
    int clscantidad_equipo_rs232 = 0;
    time_t ultima_evaluacion;
    time_t fechaocurrencia_activacion;
    time_t fechaocurrencia_desactivacion;
    // metodos
    int evaluarcompleto();
    cls_defalarmas();

  private:
    string reemplazar_simbolos(const string &cadena1);
    int leertag2(const string &dispositivo, const string &tag, struct stres *local);
    string reordenar_antes_evaluar(string in);
    int evaluar1(string p);
    string eliminar_espacios(string p);
    int ejecutar_accion(const string &accionstr, bool alarmaactivada);
    int insertar_tbhistoalarmas();
};

#endif
