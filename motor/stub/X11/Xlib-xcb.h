#pragma once
#include <xcb/xcb.h>
typedef struct _XDisplay Display;
static inline xcb_connection_t* XGetXCBConnection(Display*) { return nullptr; }
