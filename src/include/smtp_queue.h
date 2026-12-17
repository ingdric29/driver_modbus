#pragma once
#include "estructuras.h"

// Un consumidor durante la vida de los productores de alarmas.
struct SmtpWorker {
    SmtpWorker();
    ~SmtpWorker();
    SmtpWorker(const SmtpWorker &) = delete;
    SmtpWorker &operator=(const SmtpWorker &) = delete;
};
int submit_email(storigen origin, stdestino destination);
