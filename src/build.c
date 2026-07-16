#include "build.h"
#include "cross.h"
#include <stdio.h>
#include <string.h>

#ifndef _
  #ifdef RUSM_PLAT_WINDOWS
    #define _(String) (String)
  #else
    #include <libintl.h>
    #define _(String) gettext(String)
  #endif
#endif

int exec_nasm(const char *fmt, const char *flags, const char *input_file, const char *output_file);
int linkfile(const char *fmt, const char *typeofapp, char **libs, const char *input_obj, const char *output_exe);

static void parse_json_string_array(struct json_object *js_root, const char *key, char ***out_array, size_t *out_count)
{
    struct json_object *js_array;
    if (json_object_object_get_ex(js_root, key, &js_array))
    {
        if (json_object_get_type(js_array) == json_type_array)
        {
            size_t len = json_object_array_length(js_array);
            if (len == 0) return;

            char **arr = malloc(len * sizeof(char *));
            if (!arr) return;

            for (size_t i = 0; i < len; i++)
            {
                struct json_object *str_obj = json_object_array_get_idx(js_array, i);
                const char *str_val = json_object_get_string(str_obj);
                arr[i] = str_val ? strdup(str_val) : NULL;
            }

            *out_array = arr;
            *out_count = len;
        }
    }
}

int config_parse(const char *filename, BuildConf **out_conf)
{
    struct json_object *js = json_object_from_file(filename);
    if (!js)
    {
        fprintf(stderr, _("Rusm \033[31mError\033[0m: cannot open file build config file!\n"));
        return 1;
    }

    BuildConf *config = malloc(sizeof(BuildConf));
    if (!config)
    {
        json_object_put(js);
        return 1;
    }

    memset(config, 0, sizeof(BuildConf));

    struct json_object *tmp;
    if (json_object_object_get_ex(js, "project", &tmp))
        config->project_name = strdup(json_object_get_string(tmp));

    if (json_object_object_get_ex(js, "version", &tmp))
        config->version = strdup(json_object_get_string(tmp));

    if (json_object_object_get_ex(js, "format", &tmp))
        config->fmt = strdup(json_object_get_string(tmp));

    if (json_object_object_get_ex(js, "entry", &tmp))
        config->entry = strdup(json_object_get_string(tmp));

    if (json_object_object_get_ex(js, "output_dir", &tmp))
        config->output_dir = strdup(json_object_get_string(tmp));

    if (json_object_object_get_ex(js, "apptype", &tmp))
        config->apptype = strdup(json_object_get_string(tmp));

    parse_json_string_array(js, "subentries", &config->subentries, &config->subentry_count);
    parse_json_string_array(js, "deps", &config->deps, &config->dep_count);
    parse_json_string_array(js, "flags", &config->flags, &config->flag_count);
    parse_json_string_array(js, "libs", &config->libs, &config->lib_count);
        
    json_object_put(js);

    *out_conf = config;
    return 0;
}

void config_cleanup(BuildConf *config)
{
    if (!config) return;

    free(config->project_name);
    free(config->fmt);
    free(config->entry);
    free(config->version);
    free(config->output_dir);
    free(config->apptype);

    if (config->subentries)
    {
        for (size_t i = 0; i < config->subentry_count; i++)
            free(config->subentries[i]);
        free(config->subentries);
    }

    if (config->deps)
    {
        for (size_t i = 0; i < config->dep_count; i++)
            free(config->deps[i]);
        free(config->deps);
    }

    if (config->flags)
    {
        for (size_t i = 0; i < config->flag_count; i++)
            free(config->flags[i]);
        free(config->flags);
    }

    if (config->libs)
    {
        for (size_t i = 0; i < config->lib_count; i++)
            free(config->libs[i]);
        free(config->libs);
    }

    free(config);
}

void dobuild(BuildConf *config)
{
    printf(_("\033[32mInfo\033[0m: Starting build %s\n"), config->project_name);
    
    char mkdir_cmd[256];
    #if defined(RUSM_PLAT_WINDOWS)
        snprintf(mkdir_cmd, sizeof(mkdir_cmd), "if not exist \"%s\" mkdir \"%s\"", config->output_dir, config->output_dir);
    #else
        snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p ./%s", config->output_dir);
    #endif
    system(mkdir_cmd);

    char **objects = malloc(sizeof(char*) * (config->subentry_count + 1));
    size_t obj_idx = 0;

    const char *obj_ext = (strcmp(config->fmt, "win64") == 0 || strcmp(config->fmt, "win32") == 0) ? ".obj" : ".o";
    const char *exe_ext = (strcmp(config->fmt, "win64") == 0 || strcmp(config->fmt, "win32") == 0) ? ".exe" : "";

    char flagss[512] = "";
    if (config->flag_count == 0 || config->flags == NULL)
    {
        printf (_("\033[33mWarning\033[0m: No flags specified.\n"));
    }
    else
    {
        for (size_t i = 0; i < config->flag_count; i++)
        {
            strcat(flagss, config->flags[i]);
            strcat(flagss, " ");
        }
    }

    for (size_t i = 0; i < config->subentry_count; i++)
    {
        const char *pure_name = strrchr(config->subentries[i], '/');
        if (!pure_name) pure_name = strrchr(config->subentries[i], '\\');
        if (pure_name) pure_name++;
        else pure_name = config->subentries[i];

        char full_out[256];
        snprintf(full_out, sizeof(full_out), "./%s/%s%s", config->output_dir, pure_name, obj_ext);
        
        printf(_("\r\033[36mCompiling\033[0m [%zu/%zu] %-30s"), i + 1, config->subentry_count + 1, pure_name);
        fflush(stdout);

        if (exec_nasm(config->fmt, flagss, config->subentries[i], full_out) != 0) 
        {
            printf(_("\n\033[31mError\033[0m: Failed to compile %s\n"), config->subentries[i]);
            for (size_t j = 0; j < obj_idx; j++) free(objects[j]);
            free(objects);
            return;
        }

        objects[obj_idx++] = strdup(full_out);
    }

    const char *pure_entry = strrchr(config->entry, '/');
    if (!pure_entry) pure_entry = strrchr(config->entry, '\\');
    if (pure_entry) pure_entry++;
    else pure_entry = config->entry;

    char full_entry_out[256];
    snprintf(full_entry_out, sizeof(full_entry_out), "./%s/%s%s", config->output_dir, pure_entry, obj_ext);
    
    printf(_("\033[32mInfo\033[0m: Compiling entry file '%s'...\n"), config->entry);
    if (exec_nasm(config->fmt, flagss, config->entry, full_entry_out) != 0) 
    {
        fprintf(stderr, _("\033[31mError\033[0m: Failed to compile entry file\n"));
        for (size_t j = 0; j < obj_idx; j++) free(objects[j]);
        free(objects);
        return;
    }

    objects[obj_idx++] = strdup(full_entry_out);

    printf(_("\033[32mInfo\033[0m: Linking %zu object files...\n"), obj_idx);
    
    char all_objects_str[1024] = "";
    for (size_t i = 0; i < obj_idx; i++) {
        strcat(all_objects_str, "\"");
        strcat(all_objects_str, objects[i]);
        strcat(all_objects_str, "\" ");
    }

    char fulout[256];
    snprintf(fulout, sizeof(fulout), "./%s/%s%s", config->output_dir, config->project_name, exe_ext);

    if (linkfile(config->fmt, config->apptype, config->libs, all_objects_str, fulout) != 0) 
        fprintf(stderr, _("\033[31mError\033[0m: Linking failed.\n"));
    else 
        printf("\033[32mInfo\033[0m: Build success. Output: %s\n", fulout);

    for (size_t i = 0; i < obj_idx; i++) 
    {
        free(objects[i]);
    }
    free(objects);
}