#pragma once
#include "estructuras.h"
#include "cls_logger.h"
#include <curl/curl.h>
extern Logger email_log;

// Una respuesta explícita prevalece sobre el código genérico de libcurl.
inline bool smtp_retryable(CURLcode code, long smtp, bool uploading) {
    if (code == CURLE_OK || smtp >= 500) return false;
    if (smtp >= 400) return true;
    if (uploading) return false;
    return code == CURLE_COULDNT_RESOLVE_HOST || code == CURLE_COULDNT_CONNECT ||
           code == CURLE_OPERATION_TIMEDOUT || code == CURLE_SEND_ERROR ||
           code == CURLE_RECV_ERROR || code == CURLE_GOT_NOTHING;
}
int smtp_attempt(storigen origin, stdestino destination, bool &retry);
