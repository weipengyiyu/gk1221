#ifndef DEMO_MAIN_H
#define DEMO_MAIN_H

#include "common/lib/capability_set_parse_yz/capability_set_parse_yz.h"

extern capability_set_config_s g_adas_config;

/* Declared here so SVP adas_task can note TIME_PROFILE without including health_log.h */
void demo_health_note_stage_ns(const char *stage, long long elapsed_ns);

#endif
