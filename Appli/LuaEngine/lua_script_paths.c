#include "lua_script_paths.h"

#include <stdio.h>
#include <string.h>

static const char * const s_lua_script_roots[] = {
    "1:/lua",
    "1:/tmp/lua",
};

static int has_forbidden_path_text(const char *path)
{
    if ((path == NULL) || (path[0] == '\0')) {
        return 1;
    }

    for (const char *p = path; *p != '\0'; p++) {
        unsigned char ch = (unsigned char)*p;
        if ((ch < 0x20U) || (ch == 0x7FU) || (ch == '\\') || (ch == '"') || (ch == '\'')) {
            return 1;
        }
    }

    return strstr(path, "..") != NULL;
}

static int path_has_root_prefix(const char *path, const char *root)
{
    size_t root_len = strlen(root);
    return (strcmp(path, root) == 0) ||
           ((strncmp(path, root, root_len) == 0) && (path[root_len] == '/'));
}

static const char *matching_root(const char *path)
{
    for (uint32_t i = 0U; i < lua_script_root_count(); i++) {
        const char *root = lua_script_root_at(i);
        if (path_has_root_prefix(path, root)) {
            return root;
        }
    }
    return NULL;
}

static int normalize_common(const char *input, char *out, size_t out_size, int allow_empty)
{
    if ((out == NULL) || (out_size == 0U)) {
        return 0;
    }

    if (input == NULL) {
        input = "";
    }
    while ((*input == ' ') || (*input == '\t')) {
        input++;
    }

    if (input[0] == '\0') {
        if (!allow_empty) {
            return 0;
        }
        return snprintf(out, out_size, "%s", s_lua_script_roots[0]) < (int)out_size;
    }

    if ((input[0] == '/') || has_forbidden_path_text(input)) {
        return 0;
    }

    if (strncmp(input, "1:", 2) == 0) {
        if (matching_root(input) == NULL) {
            return 0;
        }
        return snprintf(out, out_size, "%s", input) < (int)out_size;
    }

    return snprintf(out, out_size, "%s/%s", s_lua_script_roots[0], input) < (int)out_size;
}

uint32_t lua_script_root_count(void)
{
    return (uint32_t)(sizeof(s_lua_script_roots) / sizeof(s_lua_script_roots[0]));
}

const char *lua_script_root_at(uint32_t index)
{
    if (index >= lua_script_root_count()) {
        return "";
    }
    return s_lua_script_roots[index];
}

int lua_script_path_is_allowed(const char *path)
{
    return (path != NULL) && (matching_root(path) != NULL) && !has_forbidden_path_text(path);
}

int lua_script_path_is_lua_file(const char *path)
{
    size_t len;

    if ((path == NULL) || (path[0] == '\0')) {
        return 0;
    }

    len = strlen(path);
    return (len > 4U) && (strcmp(&path[len - 4U], ".lua") == 0);
}

int lua_script_path_normalize_file(const char *input, char *out, size_t out_size)
{
    const char *name;

    if (!normalize_common(input, out, out_size, 0)) {
        return 0;
    }

    name = strrchr(out, '/');
    name = (name == NULL) ? out : name + 1;
    if ((name[0] == '\0') || !lua_script_path_is_lua_file(name)) {
        return 0;
    }

    return 1;
}

int lua_script_path_normalize_dir(const char *input, char *out, size_t out_size, int allow_empty)
{
    const char *name;

    if (!normalize_common(input, out, out_size, allow_empty)) {
        return 0;
    }

    name = strrchr(out, '/');
    name = (name == NULL) ? out : name + 1;
    return name[0] != '\0';
}
