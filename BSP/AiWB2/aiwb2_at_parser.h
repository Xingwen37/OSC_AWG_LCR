#ifndef __AIWB2_AT_PARSER_H
#define __AIWB2_AT_PARSER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef AIWB2_AT_PARSER_LINE_MAX
#define AIWB2_AT_PARSER_LINE_MAX 256U
#endif

#ifndef AIWB2_AT_PARSER_IPD_MAX
#define AIWB2_AT_PARSER_IPD_MAX 512U
#endif

typedef enum
{
    AIWB2_AT_EVENT_NONE = 0,
    AIWB2_AT_EVENT_LINE,
    AIWB2_AT_EVENT_PROMPT,
    AIWB2_AT_EVENT_IPD,
    AIWB2_AT_EVENT_PARSE_ERROR
} aiwb2_at_event_type_t;

typedef struct
{
    aiwb2_at_event_type_t type;
    int32_t link_id;
    uint32_t payload_len;
    uint8_t payload_truncated;
    char line[AIWB2_AT_PARSER_LINE_MAX];
    char payload[AIWB2_AT_PARSER_IPD_MAX + 1U];
} aiwb2_at_event_t;

typedef struct
{
    uint8_t state;
    uint16_t line_len;
    uint32_t ipd_len;
    uint32_t ipd_seen;
    int32_t ipd_link_id;
    uint8_t ipd_truncated;
    char line[AIWB2_AT_PARSER_LINE_MAX];
    char payload[AIWB2_AT_PARSER_IPD_MAX + 1U];
} aiwb2_at_parser_t;

void aiwb2_at_parser_init(aiwb2_at_parser_t *parser);
int aiwb2_at_parser_feed(aiwb2_at_parser_t *parser,
                           uint8_t byte,
                           aiwb2_at_event_t *event);

#ifdef __cplusplus
}
#endif

#endif /* __AIWB2_AT_PARSER_H */
