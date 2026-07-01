#ifndef __ESP8266_AT_PARSER_H
#define __ESP8266_AT_PARSER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ESP8266_AT_PARSER_LINE_MAX
#define ESP8266_AT_PARSER_LINE_MAX 256U
#endif

#ifndef ESP8266_AT_PARSER_IPD_MAX
#define ESP8266_AT_PARSER_IPD_MAX 512U
#endif

typedef enum
{
    ESP8266_AT_EVENT_NONE = 0,
    ESP8266_AT_EVENT_LINE,
    ESP8266_AT_EVENT_PROMPT,
    ESP8266_AT_EVENT_IPD,
    ESP8266_AT_EVENT_PARSE_ERROR
} esp8266_at_event_type_t;

typedef struct
{
    esp8266_at_event_type_t type;
    int32_t link_id;
    uint32_t payload_len;
    uint8_t payload_truncated;
    char line[ESP8266_AT_PARSER_LINE_MAX];
    char payload[ESP8266_AT_PARSER_IPD_MAX + 1U];
} esp8266_at_event_t;

typedef struct
{
    uint8_t state;
    uint16_t line_len;
    uint32_t ipd_len;
    uint32_t ipd_seen;
    int32_t ipd_link_id;
    uint8_t ipd_truncated;
    char line[ESP8266_AT_PARSER_LINE_MAX];
    char payload[ESP8266_AT_PARSER_IPD_MAX + 1U];
} esp8266_at_parser_t;

void esp8266_at_parser_init(esp8266_at_parser_t *parser);
int esp8266_at_parser_feed(esp8266_at_parser_t *parser,
                           uint8_t byte,
                           esp8266_at_event_t *event);

#ifdef __cplusplus
}
#endif

#endif /* __ESP8266_AT_PARSER_H */
