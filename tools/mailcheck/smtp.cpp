#include "mail.hpp"
#include <cstring>
#include <memory>
#include <stdexcept>

// Keep only a bounded enhanced status and exact, public SMTP phrases.
// In particular, never record AUTH challenges, queue IDs or arbitrary server text.
static void reply(Result &r, const char *data, size_t n) {
    if (data[1] < '0' || data[1] > '9' || data[2] < '0' || data[2] > '9' ||
        (data[3] != ' ' && data[3] != '-'))
        return;
    r.smtp = 100 * (data[0] - '0') + 10 * (data[1] - '0') + data[2] - '0';
    r.reply.clear();
    r.extended.clear();
    if (r.smtp == 220 && r.phase == "CONEXION")
        r.greeting = true;
    if (r.smtp == 250 && r.phase == "MAIL")
        r.mailAccepted = true;
    if ((r.smtp == 250 || r.smtp == 251) && r.phase == "RCPT")
        r.recipientAccepted = true;
    if (data[0] == '3' || data[3] != ' ' || n > 512)
        return;
    while (n > 4 && (data[n - 1] == '\r' || data[n - 1] == '\n'))
        --n;
    size_t i = 4;
    if (i + 2 < n && data[i] == data[0] && data[i + 1] == '.') {
        i += 2;
        for (int part = 0; part < 2; ++part) {
            size_t begin = i;
            while (i < n && data[i] >= '0' && data[i] <= '9')
                ++i;
            if (i == begin || i - begin > 3)
                return;
            if (!part && (i == n || data[i++] != '.'))
                return;
        }
        if (i < n && data[i] != ' ')
            return;
        r.extended.assign(data + 4, i - 4);
        if (i < n)
            ++i;
    }
    for (auto phrase : {"Username and Password not accepted.", "Username and Password not accepted",
                        "Authentication failed", "Authentication successful",
                        "Authentication credentials invalid", "Invalid credentials",
                        "Mailbox unavailable", "User unknown", "Mailbox full",
                        "Relay access denied", "Message rejected", "Service unavailable", "OK"}) {
        if (n - i == strlen(phrase) && !memcmp(data + i, phrase, n - i)) {
            r.reply.assign(data, n);
            break;
        }
    }
}

// Only retain known verbs, response codes and public extension names.
static int trace(CURL *, curl_infotype type, char *data, size_t size, void *p) {
    auto &r = *static_cast<Result *>(p);
    auto begins = [&](const char *s) { return size >= strlen(s) && !memcmp(data, s, strlen(s)); };
    if (type == CURLINFO_HEADER_OUT) {
        if (begins("EHLO ")) {
            r.phase = "EHLO";
            r.capabilities.clear();
        } else if (begins("STARTTLS"))
            r.phase = "TLS";
        else if (begins("AUTH "))
            r.phase = "AUTH";
        else if (begins("MAIL FROM:"))
            r.phase = "MAIL";
        else if (begins("RCPT TO:"))
            r.phase = "RCPT";
        else if (begins("DATA\r"))
            r.phase = "DATA";
    }
    if (type == CURLINFO_HEADER_IN && size >= 4 && data[0] >= '2' && data[0] <= '5') {
        reply(r, data, size);
        if (r.phase == "AUTH" && begins("235 "))
            r.authenticated = true;
        if (r.phase == "EHLO" && r.smtp == 250) {
            for (auto word : {"AUTH", "STARTTLS", "SIZE", "PIPELINING", "8BITMIME", "SMTPUTF8",
                              "DSN", "CHUNKING"})
                if (size >= 4 + strlen(word) && !memcmp(data + 4, word, strlen(word)) &&
                    r.capabilities.size() < 160)
                    r.capabilities += string(word) + " ";
        }
    }
    return 0;
}
struct Body {
    string text;
    size_t pos = 0;
    Result *result;
    bool needsAuth;
};
static size_t readBody(char *out, size_t a, size_t b, void *p) {
    auto &body = *static_cast<Body *>(p);
    if (body.needsAuth && !body.result->authenticated)
        return CURL_READFUNC_ABORT;
    auto n = std::min(a * b, body.text.size() - body.pos);
    memcpy(out, body.text.data() + body.pos, n);
    body.pos += n;
    return n;
}
Result probe(const Settings &s, const string &mode) {
    Result r;
    r.port = s.port;
    r.security = s.security;
    bool send = mode == "send", auth = mode != "check" && !s.user.empty();
    if ((auth && (s.security == "none" || s.pass.empty())) ||
        (!auth && (mode == "auth" || mode == "full")))
        throw 3;
    Body body;
    body.result = &r;
    body.needsAuth = auth;
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> recipients(nullptr,
                                                                           curl_slist_free_all);
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle(curl_easy_init(), curl_easy_cleanup);
    auto c = handle.get();
    if (!c)
        throw 1;
#define SET(option, value)                                                                         \
    do {                                                                                           \
        if (curl_easy_setopt(c, CURLOPT_##option, value) != CURLE_OK)                              \
            throw 1;                                                                               \
    } while (0)
    string url =
        (s.security == "tls" ? "smtps://" : "smtp://") + s.host + ":" + std::to_string(s.port);
    SET(URL, url.c_str());
    SET(PROXY, "");
    SET(NOSIGNAL, 1L);
    SET(TIMEOUT, long(s.timeout));
    SET(CONNECTTIMEOUT, long(s.timeout));
    SET(SSL_VERIFYPEER, 1L);
    SET(SSL_VERIFYHOST, 2L);
    SET(USE_SSL, long(s.security == "none" ? CURLUSESSL_NONE : CURLUSESSL_ALL));
    if (auto ca = getenv("SSL_CERT_FILE"))
        SET(CAINFO, ca);
    SET(DEBUGFUNCTION, trace);
    SET(DEBUGDATA, &r);
    SET(VERBOSE, 1L);
    if (auth) {
        SET(USERNAME, s.user.c_str());
        SET(PASSWORD, s.pass.c_str());
    }
    if (send) {
        body.text =
            "From: " + s.from + "\r\nTo: " + s.to +
            "\r\nSubject: AutoMonitor MailCheck 1.0.0\r\n\r\nPrueba SMTP de AutoMonitor.\r\n";
        recipients.reset(curl_slist_append(nullptr, s.to.c_str()));
        if (!recipients)
            throw 1;
        SET(MAIL_FROM, s.from.c_str());
        SET(MAIL_RCPT, recipients.get());
        SET(UPLOAD, 1L);
        SET(READFUNCTION, readBody);
        SET(READDATA, &body);
    } else
        SET(CONNECT_ONLY, 1L);
#undef SET
    auto rc = curl_easy_perform(c);
    r.transport = rc;
    curl_easy_getinfo(c, CURLINFO_OS_ERRNO, &r.networkError);
    curl_easy_getinfo(c, CURLINFO_NAMELOOKUP_TIME, &r.dns);
    curl_easy_getinfo(c, CURLINFO_CONNECT_TIME, &r.tcp);
    curl_easy_getinfo(c, CURLINFO_APPCONNECT_TIME, &r.tls);
    curl_easy_getinfo(c, CURLINFO_TOTAL_TIME, &r.total);
    // QUIT during cleanup must not replace the actual result with 221.
    curl_easy_setopt(c, CURLOPT_VERBOSE, 0L);
    handle.reset();
    if (rc == CURLE_OPERATION_TIMEDOUT)
        r.code = 11;
    else if (rc == CURLE_COULDNT_RESOLVE_HOST) {
        r.code = 4;
        r.phase = "DNS";
    } else if (rc == CURLE_COULDNT_CONNECT)
        r.code = 5;
    else if (rc == CURLE_PEER_FAILED_VERIFICATION || rc == CURLE_SSL_CONNECT_ERROR ||
             rc == CURLE_USE_SSL_FAILED || rc == CURLE_SSL_CACERT_BADFILE) {
        r.code = 6;
        r.phase = "TLS";
    } else if (rc == CURLE_LOGIN_DENIED ||
               (auth && !r.authenticated &&
                (!rc || r.phase == "AUTH" || r.phase == "MAIL" || r.phase == "DATA")))
        r.code = 7;
    else if (rc)
        r.code = r.phase == "MAIL" ? 8 : r.phase == "RCPT" ? 9 : r.phase == "DATA" ? 10 : 5;
    else if (send && r.smtp != 250)
        r.code = 10;
    else if (!send && !auth && r.smtp != 250)
        r.code = 5;
    return r;
}
