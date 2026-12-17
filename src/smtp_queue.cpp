// Cola volátil de alarmas. El reloj monotónico evita cambios por sincronización NTP.
#include "include/smtp_queue.h"
#include "include/smtp_transport.h"
#include <condition_variable>
#include <map>
#include <thread>
#include <stdexcept>

namespace {
using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::seconds;
struct Job {
    storigen origin;
    stdestino destination;
    Clock::time_point start;
    size_t attempt;
};
std::mutex guard;
std::condition_variable changed;
std::multimap<Clock::time_point, Job> jobs;
bool stopping = true;
std::thread consumer;
constexpr size_t capacity = 512;

void record(const Job &job, const std::string &message) {
    auto context = job.destination.context.substr(0, 256);
    for (char &c : context)
        if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
    email_log.registrarError("SMTP: " + context + " " + message);
}

void consume() {
    std::unique_lock<std::mutex> lock(guard);
    while (!stopping) {
        if (jobs.empty()) {
            changed.wait(lock);
            continue;
        }
        auto first = jobs.begin();
        const auto due = first->first;
        if (Clock::now() < due) {
            changed.wait_until(lock, due);
            continue;
        }
        Job job = std::move(first->second);
        jobs.erase(first);
        lock.unlock();
        try {
            const auto expires = job.start + Seconds(job.origin.ttl);
            if (Clock::now() >= expires) {
                record(job, "vigencia agotada");
            } else {
                auto copy = job.destination;
                copy.context += " intento=" + std::to_string(job.attempt + 1);
                bool retry = false;
                smtp_attempt(job.origin, copy, retry);
                if (retry) {
                    if (++job.attempt >= job.origin.schedule.size()) {
                        record(job, "intentos agotados");
                    } else {
                        auto next = job.start + Seconds(job.origin.schedule[job.attempt]);
                        // Evitar ráfagas si el transporte o la cola acumularon retraso.
                        next = std::max(next, Clock::now() + Seconds(1));
                        if (next >= expires) {
                            record(job, "sin tiempo para otro intento");
                        } else {
                            std::lock_guard<std::mutex> pending(guard);
                            jobs.emplace(next, std::move(job));
                        }
                    }
                }
            }
        } catch (const std::exception &) {
            record(job, "error interno, envío interrumpido");
        }
        lock.lock();
    }
}
} // namespace

SmtpWorker::SmtpWorker() {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        throw std::runtime_error("Fallo de inicialización SMTP");
    stopping = false;
    consumer = std::thread(consume);
}

SmtpWorker::~SmtpWorker() {
    {
        std::lock_guard<std::mutex> lock(guard);
        stopping = true;
    }
    changed.notify_one();
    consumer.join();
    if (!jobs.empty())
        email_log.registrarError("SMTP: pendientes descartados al detener=" + std::to_string(jobs.size()));
    jobs.clear();
    curl_global_cleanup();
}

int submit_email(storigen origin, stdestino destination) {
    const auto now = Clock::now();
    Job job{std::move(origin), std::move(destination), now, 0};
    {
        std::lock_guard<std::mutex> lock(guard);
        if (!stopping && jobs.size() < capacity - 1) {
            jobs.emplace(now, std::move(job));
            changed.notify_one();
            return 0;
        }
    }
    record(job, "cola llena o detenida, envío descartado");
    // Fallo terminal registrado. No volver a encolar el lote en cada evaluación.
    return 0;
}
