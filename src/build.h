#ifndef __rusm_build__
#define __rusm_build__

#include <json-c/json.h>

typedef struct {
    char *project_name;
    char *version;
    char *fmt;
    char *entry;
    char *output_dir;
    char **subentries;
    size_t subentry_count;
    char **deps;
    size_t dep_count;
    char **flags;
    size_t flag_count;
    char *apptype;
    char **libs;
    size_t lib_count;
} BuildConf;

void config_cleanup(BuildConf *config);
int config_parse(const char *filename, BuildConf **out_conf);
void dobuild(BuildConf *config);

#endif /*__rusm_build__*/