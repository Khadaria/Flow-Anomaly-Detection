#include "config.h"

/* config.c is currently empty, but can be used for any default global state if needed in the future */

/* Dummy param_get for legacy algorithms that used param lists. 
   We pass NULL params and just use the default value. */
float param_get(const void *p, const char *key, float def) {
    (void)p;
    (void)key;
    return def;
}
