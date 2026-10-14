#pragma once
#include "network_model.h"
typedef enum { NET_REFRESH_WEATHER=1,NET_REFRESH_QUOTE,NET_DOWNLOAD_PACK,NET_START_SETUP,NET_CLEAR_WIFI,NET_CITY_NEXT,NET_CITY_PREV } net_command_t;
typedef struct { bool ready,connected,provisioning,busy,synced; char status[96],ip[16],city[32]; unsigned quote_count,pack_count,setup_code; uint32_t revision; int64_t epoch; net_weather_t weather; } net_snapshot_t;
void network_start(void);
void network_command(net_command_t command);
void network_snapshot(net_snapshot_t *out);
bool network_quote(unsigned index,net_quote_t *out);
bool network_card(unsigned index,net_card_t *out);
