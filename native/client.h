#pragma once
#include <stdbool.h>
#include "draw.h"

typedef struct {
    const char *title;
    int width,height,interval;
    void (*paint)(Canvas);
    bool (*input)(int x,int y,int key);
} Client;
int run_client(Client client);
