#ifndef REQUEST_H
#define REQUEST_H

#include "common.h"

// Initialize a request structure
void request_init(request_t *req);

// Parse an HTTP request from a file descriptor
// Returns 0 on success, -1 on error (sets appropriate status code)
int parse_http_request(int fd, request_t *req, int *error_code);

// Free any allocated memory in request
void request_destroy(request_t *req);

#endif // REQUEST_H
