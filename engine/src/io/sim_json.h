#ifndef OSIM_SIM_JSON_H
#define OSIM_SIM_JSON_H

#include "json_in.h"
#include "json_out.h"

const char *sim_json(const json_document_t *doc, int action, int config, int input,
                     bool process_module, json_writer_t *writer, const char **code);

#endif
