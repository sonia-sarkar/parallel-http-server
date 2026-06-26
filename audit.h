#ifndef AUDIT_H
#define AUDIT_H

// Log a request to stderr
// Format: <METHOD>,<URI>,<Status-Code>,<Request-ID>\n
void audit_log(const char *method, const char *uri, int status_code, int request_id);

#endif // AUDIT_H
