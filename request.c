#include "request.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>

void request_init(request_t *req) {
    memset(req->method, 0, sizeof(req->method));
    memset(req->uri, 0, sizeof(req->uri));
    memset(req->version, 0, sizeof(req->version));
    req->body = NULL;
    req->body_len = 0;
    req->content_length = 0;
    req->has_content_length = 0;
    req->request_id = 0;
}

void request_destroy(request_t *req) {
    if (req->body != NULL) {
        free(req->body);
        req->body = NULL;
    }
}

// Check if character is valid for method: [A-Za-z]
static int is_valid_method_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

// Check if character is valid for URI path: [A-Za-z0-9.-]
static int is_valid_uri_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '.' || c == '-';
}

// Check if character is valid for header key: [A-Za-z0-9.-]
static int is_valid_key_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '.' || c == '-';
}

// Check if character is printable ASCII (space to tilde): [ -~]
static int is_valid_value_char(char c) {
    return c >= 32 && c <= 126;
}

// Validate method format: [A-Za-z]{1,8}
static int validate_method(const char *method) {
    size_t len = strlen(method);
    if (len < 1 || len > 8) return 0;
    for (size_t i = 0; i < len; i++) {
        if (!is_valid_method_char(method[i])) return 0;
    }
    return 1;
}

// Validate URI format: /[A-Za-z0-9.-]{1,63}
static int validate_uri(const char *uri) {
    size_t len = strlen(uri);
    if (len < 2 || len > 64) return 0;  // Must have / plus at least 1 char
    if (uri[0] != '/') return 0;
    for (size_t i = 1; i < len; i++) {
        if (!is_valid_uri_char(uri[i])) return 0;
    }
    return 1;
}

// Validate version format: HTTP/[0-9].[0-9]
static int validate_version(const char *version) {
    if (strlen(version) != 8) return 0;
    if (strncmp(version, "HTTP/", 5) != 0) return 0;
    if (!isdigit((unsigned char)version[5])) return 0;
    if (version[6] != '.') return 0;
    if (!isdigit((unsigned char)version[7])) return 0;
    return 1;
}

// Parse the request line: method SP uri SP version CRLF
static int parse_request_line(const char *line, int line_len, request_t *req) {
    // Find first space (after method)
    int method_end = -1;
    for (int i = 0; i < line_len; i++) {
        if (line[i] == ' ') {
            method_end = i;
            break;
        }
    }
    if (method_end == -1 || method_end == 0) return -1;
    if (method_end > MAX_METHOD_LEN) return -1;

    // Find second space (after URI)
    int uri_end = -1;
    for (int i = method_end + 1; i < line_len; i++) {
        if (line[i] == ' ') {
            uri_end = i;
            break;
        }
    }
    if (uri_end == -1) return -1;

    int uri_len = uri_end - method_end - 1;
    if (uri_len < 1 || uri_len > MAX_URI_LEN) return -1;

    int version_len = line_len - uri_end - 1;
    if (version_len < 1 || version_len > MAX_VERSION_LEN) return -1;

    // Copy method
    strncpy(req->method, line, method_end);
    req->method[method_end] = '\0';

    // Copy URI
    strncpy(req->uri, line + method_end + 1, uri_len);
    req->uri[uri_len] = '\0';

    // Copy version
    strncpy(req->version, line + uri_end + 1, version_len);
    req->version[version_len] = '\0';

    // Validate all components
    if (!validate_method(req->method)) return -1;
    if (!validate_uri(req->uri)) return -1;
    if (!validate_version(req->version)) return -1;

    return 0;
}

// Parse a single header line
static int parse_header_line(const char *line, int line_len, request_t *req) {
    // Find colon
    int colon_pos = -1;
    for (int i = 0; i < line_len; i++) {
        if (line[i] == ':') {
            colon_pos = i;
            break;
        }
    }
    if (colon_pos == -1 || colon_pos == 0) return -1;

    // Validate key length
    if (colon_pos > MAX_KEY_LEN) return -1;

    // Check for space after colon
    if (colon_pos + 1 >= line_len || line[colon_pos + 1] != ' ') return -1;

    // Validate key characters
    for (int i = 0; i < colon_pos; i++) {
        if (!is_valid_key_char(line[i])) return -1;
    }

    // Value starts after ": "
    int value_start = colon_pos + 2;
    int value_len = line_len - value_start;

    // Validate value length
    if (value_len > MAX_VALUE_LEN) return -1;

    // Validate value characters
    for (int i = value_start; i < line_len; i++) {
        if (!is_valid_value_char(line[i])) return -1;
    }

    // Extract key for comparison
    char key[MAX_KEY_LEN + 1];
    strncpy(key, line, colon_pos);
    key[colon_pos] = '\0';

    // Check for Content-Length header
    if (strcmp(key, "Content-Length") == 0) {
        char value[MAX_VALUE_LEN + 1];
        strncpy(value, line + value_start, value_len);
        value[value_len] = '\0';

        // Parse content length value
        char *endptr;
        long cl = strtol(value, &endptr, 10);
        if (*endptr != '\0' || cl < 0) return -1;

        req->content_length = (size_t)cl;
        req->has_content_length = 1;
    }

    // Check for Request-Id header
    if (strcmp(key, "Request-Id") == 0) {
        char value[MAX_VALUE_LEN + 1];
        strncpy(value, line + value_start, value_len);
        value[value_len] = '\0';

        // Parse request ID value
        char *endptr;
        long rid = strtol(value, &endptr, 10);
        if (*endptr != '\0' || rid < 0) return -1;

        req->request_id = (int)rid;
    }

    return 0;
}

int parse_http_request(int fd, request_t *req, int *error_code) {
    char buf[MAX_HEADER_SIZE + 1];
    int buf_len = 0;
    int request_line_parsed = 0;
    int headers_done = 0;
    int header_end_pos = 0;  // Position right after the empty line

    *error_code = 400;  // Default to Bad Request

    // Read data until we find the end of headers (\r\n\r\n)
    while (buf_len < MAX_HEADER_SIZE && !headers_done) {
        ssize_t bytes = read(fd, buf + buf_len, MAX_HEADER_SIZE - buf_len);
        if (bytes <= 0) {
            // Connection closed or error before headers complete
            return -1;
        }
        buf_len += bytes;
        buf[buf_len] = '\0';

        // Look for end of headers
        if (buf_len >= 4) {
            for (int i = 0; i <= buf_len - 4; i++) {
                if (buf[i] == '\r' && buf[i+1] == '\n' && 
                    buf[i+2] == '\r' && buf[i+3] == '\n') {
                    headers_done = 1;
                    header_end_pos = i + 4;
                    break;
                }
            }
        }
    }

    if (!headers_done) {
        return -1;  // Headers too large or incomplete
    }

    // Parse the headers
    int pos = 0;
    while (pos < header_end_pos) {
        // Find end of this line
        int line_end = -1;
        for (int i = pos; i < header_end_pos - 1; i++) {
            if (buf[i] == '\r' && buf[i+1] == '\n') {
                line_end = i;
                break;
            }
        }
        
        if (line_end == -1) {
            break;  // No more lines
        }

        int line_len = line_end - pos;
        
        if (line_len == 0) {
            // Empty line - end of headers
            pos = line_end + 2;
            break;
        }

        if (!request_line_parsed) {
            // Parse request line
            if (parse_request_line(buf + pos, line_len, req) != 0) {
                return -1;
            }
            request_line_parsed = 1;
        } else {
            // Parse header line
            if (parse_header_line(buf + pos, line_len, req) != 0) {
                return -1;
            }
        }

        pos = line_end + 2;  // Skip past \r\n
    }

    if (!request_line_parsed) {
        return -1;
    }

    // Check HTTP version
    if (strcmp(req->version, "HTTP/1.1") != 0) {
        *error_code = 505;
        return -1;
    }

    // Read body if Content-Length was specified
    if (req->has_content_length && req->content_length > 0) {
        req->body = malloc(req->content_length);
        if (req->body == NULL) {
            *error_code = 500;
            return -1;
        }

        size_t body_read = 0;

        // First, use any data already read into buf (after headers)
        int already_read = buf_len - header_end_pos;
        if (already_read > 0) {
            size_t to_copy = ((size_t)already_read < req->content_length) 
                           ? (size_t)already_read : req->content_length;
            memcpy(req->body, buf + header_end_pos, to_copy);
            body_read = to_copy;
        }

        // Read remaining body data
        while (body_read < req->content_length) {
            ssize_t bytes = read(fd, req->body + body_read, req->content_length - body_read);
            if (bytes <= 0) {
                free(req->body);
                req->body = NULL;
                *error_code = 400;
                return -1;
            }
            body_read += bytes;
        }

        req->body_len = req->content_length;
    }

    return 0;
}
