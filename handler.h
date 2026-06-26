#ifndef HANDLER_H
#define HANDLER_H

#include "common.h"

// Handle a request and populate the response
// Returns 0 on success
int handle_request(request_t *req, response_t *resp);

#endif // HANDLER_H
