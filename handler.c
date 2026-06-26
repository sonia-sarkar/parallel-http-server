#include "handler.h"
#include "response.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

// Get filename from URI (skip the leading '/')
static const char *get_filename(const char *uri) {
    if (uri[0] == '/') {
        return uri + 1;
    }
    return uri;
}

// Handle GET request
static int handle_get(request_t *req, response_t *resp) {
    const char *filename = get_filename(req->uri);

    // Check if file exists
    struct stat st;
    if (stat(filename, &st) != 0) {
        if (errno == ENOENT) {
            response_init(resp, 404);
            const char *body = get_default_body(404);
            response_set_body(resp, (char *)body, strlen(body), 0);
            return 0;
        } else {
            response_init(resp, 403);
            const char *body = get_default_body(403);
            response_set_body(resp, (char *)body, strlen(body), 0);
            return 0;
        }
    }

    // Check if it's a regular file
    if (!S_ISREG(st.st_mode)) {
        response_init(resp, 403);
        const char *body = get_default_body(403);
        response_set_body(resp, (char *)body, strlen(body), 0);
        return 0;
    }

    // Try to open file for reading
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        if (errno == EACCES) {
            response_init(resp, 403);
            const char *body = get_default_body(403);
            response_set_body(resp, (char *)body, strlen(body), 0);
        } else {
            response_init(resp, 500);
            const char *body = get_default_body(500);
            response_set_body(resp, (char *)body, strlen(body), 0);
        }
        return 0;
    }

    // Get file size
    size_t file_size = st.st_size;

    // Allocate buffer for file contents
    char *file_buf = NULL;
    if (file_size > 0) {
        file_buf = malloc(file_size);
        if (file_buf == NULL) {
            close(fd);
            response_init(resp, 500);
            const char *body = get_default_body(500);
            response_set_body(resp, (char *)body, strlen(body), 0);
            return 0;
        }

        // Read file contents
        size_t total_read = 0;
        while (total_read < file_size) {
            ssize_t n = read(fd, file_buf + total_read, file_size - total_read);
            if (n <= 0) {
                free(file_buf);
                close(fd);
                response_init(resp, 500);
                const char *body = get_default_body(500);
                response_set_body(resp, (char *)body, strlen(body), 0);
                return 0;
            }
            total_read += n;
        }
    }

    close(fd);

    // Success
    response_init(resp, 200);
    response_set_body(resp, file_buf, file_size, file_buf != NULL ? 1 : 0);
    return 0;
}

// Handle PUT request
static int handle_put(request_t *req, response_t *resp) {
    const char *filename = get_filename(req->uri);

    // Check if file exists (for 200 vs 201 response)
    int file_exists = (access(filename, F_OK) == 0);

    // Open file for writing (create if doesn't exist, truncate if exists)
    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        if (errno == EACCES) {
            response_init(resp, 403);
            const char *body = get_default_body(403);
            response_set_body(resp, (char *)body, strlen(body), 0);
        } else {
            response_init(resp, 500);
            const char *body = get_default_body(500);
            response_set_body(resp, (char *)body, strlen(body), 0);
        }
        return 0;
    }

    // Write body to file if present
    if (req->body != NULL && req->body_len > 0) {
        size_t total_written = 0;
        while (total_written < req->body_len) {
            ssize_t n = write(fd, req->body + total_written, req->body_len - total_written);
            if (n <= 0) {
                close(fd);
                response_init(resp, 500);
                const char *body = get_default_body(500);
                response_set_body(resp, (char *)body, strlen(body), 0);
                return 0;
            }
            total_written += n;
        }
    }

    close(fd);

    // Success - return 200 if file existed, 201 if created
    int status = file_exists ? 200 : 201;
    response_init(resp, status);
    const char *body = get_default_body(status);
    response_set_body(resp, (char *)body, strlen(body), 0);
    return 0;
}

int handle_request(request_t *req, response_t *resp) {
    // Check method
    if (strcmp(req->method, "GET") == 0) {
        return handle_get(req, resp);
    } else if (strcmp(req->method, "PUT") == 0) {
        return handle_put(req, resp);
    } else {
        // Method not implemented
        response_init(resp, 501);
        const char *body = get_default_body(501);
        response_set_body(resp, (char *)body, strlen(body), 0);
        return 0;
    }
}
