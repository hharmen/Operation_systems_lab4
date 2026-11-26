#pragma once

#define BUF_SIZE 4096

typedef struct {
    int done;
    int len;
    char data[BUF_SIZE];
} Shared;

