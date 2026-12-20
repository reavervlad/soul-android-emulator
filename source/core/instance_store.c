/*
 * Soul Android Emulator - Instance persistence
 * Minimal dependency-free JSON writer/reader for the instance store.
 * The format is owned by this module; unknown keys on load are skipped
 * so newer/older files keep working.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include "soul_android.h"
#include "instance_store.h"

// 16 instances * ~700 bytes is well below this bound
#define STORE_JSON_MAX 262144

static void store_dir(char* buf, size_t size) {
    const char* dir = getenv("SOUL_DATA_DIR");
    if (dir && *dir) {
        snprintf(buf, size, "%s", dir);
        return;
    }
    const char* home = getenv("HOME");
    if (!home || !*home) home = "/tmp";
    snprintf(buf, size, "%s/.soul-android", home);
}

const char* instance_store_path(char* buf, size_t buf_size) {
    char dir[1024];
    store_dir(dir, sizeof(dir));
    snprintf(buf, buf_size, "%s/instances.json", dir);
    return buf;
}

static void json_escape(const char* in, char* out, size_t out_size) {
    size_t o = 0;
    for (const unsigned char* p = (const unsigned char*)in;
         *p && o + 7 < out_size; p++) {
        switch (*p) {
            case '"':  out[o++] = '\\'; out[o++] = '"';  break;
            case '\\': out[o++] = '\\'; out[o++] = '\\'; break;
            case '\n': out[o++] = '\\'; out[o++] = 'n';  break;
            case '\r': out[o++] = '\\'; out[o++] = 'r';  break;
            case '\t': out[o++] = '\\'; out[o++] = 't';  break;
            default:
                if (*p < 0x20) {
                    snprintf(out + o, 8, "\\u%04x", (unsigned)*p);
                    o += 6;
                } else {
                    out[o++] = (char)*p;
                }
        }
    }
    out[o] = '\0';
}

static const char* bool_str(bool v) {
    return v ? "true" : "false";
}

int instance_store_save(const InstanceInfo* instances, int max_count) {
    char* json = malloc(STORE_JSON_MAX);
    if (!json) return -1;

    int rc = instance_store_json(instances, max_count, json, STORE_JSON_MAX);
    if (rc != 0) {
        free(json);
        return -1;
    }

    char dir[1024];
    store_dir(dir, sizeof(dir));
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) {
        free(json);
        return -1;
    }

    char path[1200];
    instance_store_path(path, sizeof(path));
    char tmp[1240];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    FILE* f = fopen(tmp, "w");
    if (!f) {
        free(json);
        return -1;
    }
    size_t len = strlen(json);
    bool ok = fwrite(json, 1, len, f) == len;
    ok = ok && (fclose(f) == 0);
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        free(json);
        return -1;
    }
    free(json);
    return 0;
}

// ---- tiny JSON reader (schema-aware, tolerant to unknown keys) ----

typedef struct {
    const char* p;
    const char* end;
} jcursor;

static void jskip_ws(jcursor* c) {
    while (c->p < c->end &&
           (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r')) {
        c->p++;
    }
}

static bool jpeek(jcursor* c, char ch) {
    jskip_ws(c);
    return c->p < c->end && *c->p == ch;
}

static bool jeat(jcursor* c, char ch) {
    if (jpeek(c, ch)) { c->p++; return true; }
    return false;
}

static bool jread_string(jcursor* c, char* out, size_t out_size) {
    if (!jeat(c, '"')) return false;
    size_t o = 0;
    while (c->p < c->end && *c->p != '"') {
        char ch = *c->p++;
        if (ch == '\\' && c->p < c->end) {
            char esc = *c->p++;
            switch (esc) {
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                case 't':  ch = '\t'; break;
                case '"':  ch = '"';  break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/';  break;
                default:   ch = esc;  break; // tolerate \uXXXX loosely: keep raw
            }
        }
        if (o + 1 < out_size) out[o++] = ch;
    }
    out[o] = '\0';
    return jeat(c, '"');
}

static bool jread_number(jcursor* c, long long* out) {
    jskip_ws(c);
    char* endp = NULL;
    long long v = strtoll(c->p, &endp, 10);
    if (endp == c->p) return false;
    c->p = endp;
    *out = v;
    return true;
}

// Skip any JSON value (object/array/string/number/true/false/null).
static bool jskip_value(jcursor* c) {
    jskip_ws(c);
    if (c->p >= c->end) return false;
    char ch = *c->p;
    if (ch == '"') {
        char tmp[1024];
        return jread_string(c, tmp, sizeof(tmp));
    }
    if (ch == '{' || ch == '[') {
        char open = ch, close = (ch == '{') ? '}' : ']';
        int depth = 0;
        while (c->p < c->end) {
            char k = *c->p++;
            if (k == '"') { // skip string literal
                c->p--;
                char tmp[256];
                if (!jread_string(c, tmp, sizeof(tmp))) return false;
                continue;
            }
            if (k == open) depth++;
            else if (k == close) {
                depth--;
                if (depth == 0) return true;
            }
        }
        return false;
    }
    // number / true / false / null
    while (c->p < c->end && *c->p != ',' && *c->p != '}' && *c->p != ']') {
        c->p++;
    }
    return true;
}

static bool jread_bool(jcursor* c, bool* out) {
    jskip_ws(c);
    if (c->end - c->p >= 4 && strncmp(c->p, "true", 4) == 0) {
        c->p += 4; *out = true; return true;
    }
    if (c->end - c->p >= 5 && strncmp(c->p, "false", 5) == 0) {
        c->p += 5; *out = false; return true;
    }
    return false;
}

// Parse one flat JSON object into key/value calls. Returns true when the
// closing '}' was consumed. Callback-driven to reuse for config objects.
typedef void (*jkv_fn)(void* ctx, const char* key, jcursor* c);

static bool jwalk_object(jcursor* c, void* ctx, jkv_fn on_kv) {
    if (!jeat(c, '{')) return false;
    if (jeat(c, '}')) return true;
    for (;;) {
        char key[128];
        if (!jread_string(c, key, sizeof(key))) return false;
        if (!jeat(c, ':')) return false;
        on_kv(ctx, key, c);
        if (jeat(c, ',')) continue;
        return jeat(c, '}');
    }
}

typedef struct {
    InstanceInfo* inst;
    bool have_id;
} inst_ctx;

static void config_kv(void* vctx, const char* key, jcursor* c) {
    InstanceConfig* cfg = &((inst_ctx*)vctx)->inst->config;
    long long num = 0;
    if (strcmp(key, "name") == 0) {
        jread_string(c, cfg->name, sizeof(cfg->name));
    } else if (strcmp(key, "android_version") == 0) {
        jread_string(c, cfg->android_version, sizeof(cfg->android_version));
    } else if (strcmp(key, "iso_path") == 0) {
        jread_string(c, cfg->iso_path, sizeof(cfg->iso_path));
    } else if (strcmp(key, "shared_folder") == 0) {
        jread_string(c, cfg->shared_folder, sizeof(cfg->shared_folder));
    } else if (strcmp(key, "cpu_cores") == 0 && jread_number(c, &num)) {
        cfg->cpu_cores = (int)num;
    } else if (strcmp(key, "ram_mb") == 0 && jread_number(c, &num)) {
        cfg->ram_mb = (int)num;
    } else if (strcmp(key, "storage_gb") == 0 && jread_number(c, &num)) {
        cfg->storage_gb = (int)num;
    } else if (strcmp(key, "width") == 0 && jread_number(c, &num)) {
        cfg->width = (int)num;
    } else if (strcmp(key, "height") == 0 && jread_number(c, &num)) {
        cfg->height = (int)num;
    } else if (strcmp(key, "dpi") == 0 && jread_number(c, &num)) {
        cfg->dpi = (int)num;
    } else if (strcmp(key, "graphics") == 0 && jread_number(c, &num)) {
        cfg->graphics = (GraphicsBackend)num;
    } else if (strcmp(key, "network") == 0 && jread_number(c, &num)) {
        cfg->network = (NetworkMode)num;
    } else if (strcmp(key, "profile") == 0 && jread_number(c, &num)) {
        cfg->profile = (PerformanceProfile)num;
    } else if (strcmp(key, "enable_root") == 0) {
        jread_bool(c, &cfg->enable_root);
    } else if (strcmp(key, "enable_adb") == 0) {
        jread_bool(c, &cfg->enable_adb);
    } else if (strcmp(key, "enable_keyboard_mapping") == 0) {
        jread_bool(c, &cfg->enable_keyboard_mapping);
    } else if (strcmp(key, "enable_gamepad") == 0) {
        jread_bool(c, &cfg->enable_gamepad);
    } else {
        jskip_value(c);
    }
}

static void instance_kv(void* vctx, const char* key, jcursor* c) {
    inst_ctx* ictx = (inst_ctx*)vctx;
    long long num = 0;
    if (strcmp(key, "id") == 0 && jread_number(c, &num)) {
        ictx->inst->id = (int)num;
        ictx->have_id = num > 0;
    } else if (strcmp(key, "state") == 0 && jread_number(c, &num)) {
        if (num >= 0 && num <= INSTANCE_STATE_ERROR) {
            ictx->inst->state = (InstanceState)num;
        }
    } else if (strcmp(key, "pid") == 0 && jread_number(c, &num)) {
        ictx->inst->pid = (uint64_t)num;
    } else if (strcmp(key, "adb_port") == 0 && jread_number(c, &num)) {
        ictx->inst->adb_port = (int)num;
    } else if (strcmp(key, "config") == 0) {
        jwalk_object(c, ictx, config_kv);
    } else {
        jskip_value(c);
    }
}

int instance_store_load(InstanceInfo* instances, int max_count) {
    char path[1200];
    instance_store_path(path, sizeof(path));

    FILE* f = fopen(path, "rb");
    if (!f) return 0; // no store yet: not an error

    char* data = malloc(STORE_JSON_MAX);
    if (!data) { fclose(f); return -1; }
    size_t len = fread(data, 1, STORE_JSON_MAX - 1, f);
    fclose(f);
    data[len] = '\0';

    jcursor c = { data, data + len };

    // Find the "instances" array
    while (c.p < c.end) {
        if (strncmp(c.p, "\"instances\"", 11) == 0) break;
        c.p++;
    }
    int loaded = 0;
    if (c.p >= c.end) { free(data); return 0; }
    c.p += 11;
    if (!jeat(&c, ':') || !jeat(&c, '[')) { free(data); return 0; }

    while (loaded < max_count) {
        memset(&instances[loaded], 0, sizeof(InstanceInfo));
        inst_ctx ictx = { &instances[loaded], false };
        bool closed = jwalk_object(&c, &ictx, instance_kv);
        if (ictx.have_id) {
            loaded++;
        }
        if (!closed) break;
        if (jeat(&c, ',')) continue;
        jeat(&c, ']');
        break;
    }

    free(data);
    return loaded;
}

int instance_store_json(const InstanceInfo* instances, int count,
                        char* buf, size_t buf_size) {
    size_t o = 0;
    #define EMIT(...) do { \
        int _n = snprintf(buf + o, buf_size - o, __VA_ARGS__); \
        if (_n < 0 || (size_t)_n >= buf_size - o) return -1; \
        o += (size_t)_n; \
    } while (0)

    EMIT("{\n  \"version\": 1,\n  \"instances\": [");
    bool first = true;
    for (int i = 0; i < count; i++) {
        if (instances[i].id <= 0) continue;
        const InstanceInfo* it = &instances[i];
        const InstanceConfig* cfg = &it->config;
        char name_esc[1024];
        char iso_esc[2100];
        char shared_esc[2100];
        json_escape(cfg->name, name_esc, sizeof(name_esc));
        json_escape(cfg->iso_path, iso_esc, sizeof(iso_esc));
        json_escape(cfg->shared_folder, shared_esc, sizeof(shared_esc));

        EMIT("%s\n    {\"id\": %d, \"state\": %d, \"pid\": %llu, \"adb_port\": %d,\n"
             "     \"config\": {"
             "\"name\": \"%s\", \"android_version\": \"%s\", "
             "\"cpu_cores\": %d, \"ram_mb\": %d, \"storage_gb\": %d, "
             "\"width\": %d, \"height\": %d, \"dpi\": %d, "
             "\"graphics\": %d, \"network\": %d, \"profile\": %d, "
             "\"enable_root\": %s, \"enable_adb\": %s, "
             "\"enable_keyboard_mapping\": %s, \"enable_gamepad\": %s, "
             "\"iso_path\": \"%s\", \"shared_folder\": \"%s\"}}",
             first ? "" : ",",
             it->id, (int)it->state, (unsigned long long)it->pid, it->adb_port,
             name_esc, cfg->android_version,
             cfg->cpu_cores, cfg->ram_mb, cfg->storage_gb,
             cfg->width, cfg->height, cfg->dpi,
             (int)cfg->graphics, (int)cfg->network, (int)cfg->profile,
             bool_str(cfg->enable_root), bool_str(cfg->enable_adb),
             bool_str(cfg->enable_keyboard_mapping), bool_str(cfg->enable_gamepad),
             iso_esc, shared_esc);
        first = false;
    }
    EMIT("\n  ]\n}\n");
    #undef EMIT
    return 0;
}
