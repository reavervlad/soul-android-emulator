/*
 * Soul Android Emulator - Instance persistence
 * Saves and loads emulator instances as JSON in
 *   $SOUL_DATA_DIR/instances.json  (or $HOME/.soul-android/instances.json)
 */
#ifndef SOUL_INSTANCE_STORE_H
#define SOUL_INSTANCE_STORE_H

#include "soul_android.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Persist all instances with id > 0. Returns the number written, or -1 on error.
int instance_store_save(const InstanceInfo* instances, int max_count);

// Load instances from disk into the array. Returns the number loaded (0 if
// the store does not exist yet), or -1 on error. Malformed entries are
// skipped; the array is zeroed by the caller.
int instance_store_load(InstanceInfo* instances, int max_count);

// Render instances as a JSON document (machine-readable CLI output).
// Returns 0 on success, -1 if the buffer is too small.
int instance_store_json(const InstanceInfo* instances, int count,
                        char* buf, size_t buf_size);

// Path of the backing store file (for diagnostics). Returns buf.
const char* instance_store_path(char* buf, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif // SOUL_INSTANCE_STORE_H
