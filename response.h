#ifndef RESPONSE_H
#define RESPONSE_H

#include "common.h"

// Initialize a response structure
void response_init(response_t *resp, int status_code);

// Set the response body (does not copy, just stores pointer)
void response_set_body(response_t *resp, char *body, size_t len, int allocated);

// Send the response to the client
int send_response(int fd, response_t *resp);

// Get the status phrase for a status code
const char *get_status_phrase(int status_code);

// Get the default body for a status code
const char *get_default_body(int status_code);

// Free any allocated memory in response
void response_destroy(response_t *resp);

#endif // RESPONSE_H
