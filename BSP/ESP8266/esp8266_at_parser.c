#include "esp8266_at_parser.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define PARSER_STATE_LINE 0U
#define PARSER_STATE_IPD  1U

static void clear_event(esp8266_at_event_t *event)
{
    if (event != NULL)
    {
        memset(event, 0, sizeof(*event));
        event->link_id = -1;
    }
}

static void reset_line(esp8266_at_parser_t *parser)
{
    parser->line_len = 0U;
    parser->line[0] = '\0';
}

static bool parse_ipd_header(const char *text, int32_t *link_id, uint32_t *len)
{
    char *end;
    long parsed_link;
    unsigned long parsed_len;

    if (strncmp(text, "+IPD,", 5U) != 0)
    {
        return false;
    }

    parsed_link = strtol(&text[5], &end, 10);
    if ((end == &text[5]) || (*end != ',') || (parsed_link < 0) || (parsed_link > 4))
    {
        return false;
    }

    parsed_len = strtoul(end + 1, &end, 10);
    if ((end == NULL) || (*end != '\0'))
    {
        return false;
    }

    *link_id = (int32_t)parsed_link;
    *len = (uint32_t)parsed_len;
    return true;
}

void esp8266_at_parser_init(esp8266_at_parser_t *parser)
{
    if (parser == NULL)
    {
        return;
    }

    memset(parser, 0, sizeof(*parser));
    parser->ipd_link_id = -1;
}

int esp8266_at_parser_feed(esp8266_at_parser_t *parser,
                           uint8_t byte,
                           esp8266_at_event_t *event)
{
    if ((parser == NULL) || (event == NULL))
    {
        return 0;
    }

    clear_event(event);

    if (parser->state == PARSER_STATE_IPD)
    {
        if (parser->ipd_seen < ESP8266_AT_PARSER_IPD_MAX)
        {
            parser->payload[parser->ipd_seen] = (char)byte;
        }
        else
        {
            parser->ipd_truncated = 1U;
        }

        parser->ipd_seen++;
        if (parser->ipd_seen >= parser->ipd_len)
        {
            uint32_t copy_len = parser->ipd_len;
            if (copy_len > ESP8266_AT_PARSER_IPD_MAX)
            {
                copy_len = ESP8266_AT_PARSER_IPD_MAX;
            }
            parser->payload[copy_len] = '\0';
            event->type = ESP8266_AT_EVENT_IPD;
            event->link_id = parser->ipd_link_id;
            event->payload_len = copy_len;
            event->payload_truncated = parser->ipd_truncated;
            memcpy(event->payload, parser->payload, copy_len + 1U);

            parser->state = PARSER_STATE_LINE;
            parser->ipd_link_id = -1;
            parser->ipd_len = 0U;
            parser->ipd_seen = 0U;
            parser->ipd_truncated = 0U;
            reset_line(parser);
            return 1;
        }

        return 0;
    }

    if ((byte == (uint8_t)'>') && (parser->line_len == 0U))
    {
        event->type = ESP8266_AT_EVENT_PROMPT;
        return 1;
    }

    if ((byte == (uint8_t)'\r') || (byte == (uint8_t)'\0'))
    {
        return 0;
    }

    if (byte == (uint8_t)':')
    {
        int32_t link_id = -1;
        uint32_t len = 0U;
        parser->line[parser->line_len] = '\0';
        if (parse_ipd_header(parser->line, &link_id, &len))
        {
            if (len == 0U)
            {
                event->type = ESP8266_AT_EVENT_IPD;
                event->link_id = link_id;
                reset_line(parser);
                return 1;
            }

            parser->state = PARSER_STATE_IPD;
            parser->ipd_link_id = link_id;
            parser->ipd_len = len;
            parser->ipd_seen = 0U;
            parser->ipd_truncated = 0U;
            return 0;
        }
    }

    if (byte == (uint8_t)'\n')
    {
        parser->line[parser->line_len] = '\0';
        if (parser->line_len == 0U)
        {
            reset_line(parser);
            return 0;
        }

        event->type = ESP8266_AT_EVENT_LINE;
        strncpy(event->line, parser->line, sizeof(event->line) - 1U);
        reset_line(parser);
        return 1;
    }

    if (parser->line_len >= (ESP8266_AT_PARSER_LINE_MAX - 1U))
    {
        reset_line(parser);
        event->type = ESP8266_AT_EVENT_PARSE_ERROR;
        return 1;
    }

    parser->line[parser->line_len++] = (char)byte;
    parser->line[parser->line_len] = '\0';
    return 0;
}
