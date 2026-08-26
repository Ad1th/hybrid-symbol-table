#include "hst_hash.h"

/* Non-inline exports if required by external callers */
uint32_t hst_hash_mix_func(uint32_t sym_id, uint32_t scope_id) {
    return hst_hash_mix(sym_id, scope_id);
}

uint32_t hst_hash_string_func(const char *str, size_t len) {
    return hst_hash_string(str, len);
}
