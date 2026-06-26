#include "audit.h"
#include <stdio.h>

void audit_log(const char *method, const char *uri, int status_code, int request_id) {
    fprintf(stderr, "%s,%s,%d,%d\n", method, uri, status_code, request_id);
}
