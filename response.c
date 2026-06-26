#include "response.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void response_init(response_t *resp, int status_code) {
    resp->status_code = status_code;
    resp->body = NULL;
    resp->body_len = 0;
    resp->body_allocated = 0;
}

void response_set_body(response_t *resp, char *body, size_t len, int allocated) {
    resp->body = body;
    resp->body_len = len;
    resp->body_allocated = allocated;
}

void response_destroy(response_t *resp) {
    if (resp->body_allocated && resp->body != NULL) {
        free(resp->body);
        resp->body = NULL;
    }
}

const char *get_status_phrase(int status_code) {
    switch (status_code) {
        case 200: return "OK";
        case 201: return "Created";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 505: return "Version Not Supported";
        default:  return "Unknown";
    }
}

const char *get_default_body(int status_code) {
    switch (status_code) {
        case 200: return "OK\n";
        case 201: return "Created\n";
        case 400: return "Bad Request\n";
        case 403: return "Forbidden\n";
        case 404: return "Not Found\n";
        case 500: return "Internal Server Error\n";
        case 501: return "Not Implemented\n";
        case 505: return "Version Not Supported\n";
        default:  return "Unknown\n";
    }
}

// Write all bytes to file descriptor
static int write_all(int fd, const char *buf, size_t len) {
    size_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, buf + written, len - written);
        if (n <= 0) {
            return -1;
        }
        written += n;
    }
    return 0;
}

int send_response(int fd, response_t *resp) {
    char header[256];
    const char *phrase = get_status_phrase(resp->status_code);

    // Build status line and Content-Length header
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Length: %zu\r\n\r\n",
        resp->status_code, phrase, resp->body_len);

    if (header_len < 0 || header_len >= (int)sizeof(header)) {
        return -1;
    }

    // Send header
    if (write_all(fd, header, header_len) != 0) {
        return -1;
    }

    // Send body if present
    if (resp->body != NULL && resp->body_len > 0) {
        if (write_all(fd, resp->body, resp->body_len) != 0) {
            return -1;
        }
    }

    return 0;
}
