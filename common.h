#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <stdint.h>

// Constants
#define MAX_HEADER_SIZE    2048
#define MAX_METHOD_LEN     8
#define MAX_URI_LEN        64    // 1 for '/' + 63 for name
#define MAX_VERSION_LEN    16
#define MAX_KEY_LEN        128
#define MAX_VALUE_LEN      128
#define BUFFER_SIZE        4096

// Request structure
typedef struct {
    char method[MAX_METHOD_LEN + 1];
    char uri[MAX_URI_LEN + 1];
    char version[MAX_VERSION_LEN + 1];
    char *body;
    size_t body_len;
    size_t content_length;
    int has_content_length;
    int request_id;
} request_t;

// Response structure
typedef struct {
    int status_code;
    char *body;
    size_t body_len;
    int body_allocated;  // Whether body needs to be freed
} response_t;

#endif // COMMON_H
