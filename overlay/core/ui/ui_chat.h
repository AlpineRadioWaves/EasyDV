// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// EasyDV: the messenger (TOOLS > MESSENGER, ui_chat.c). One list of chats, a chat with each station or talk group as
// bubbles, typing with the keys, quick texts from the codeplug editor. A chat goes by DMR (a text message to a DMR ID,
// the ID from the ID database when a call sign is typed) or by APRS (a message to a call sign, with its ack). The
// radio core and the APRS engine send and receive; this keeps the chats in RAM, the newest a little over 2 KB.
#ifndef UI_CHAT_H
#define UI_CHAT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "ui_nav.h"

#if UI_CHAT
// The quick texts (#), as the codeplug editor writes them: the version (1), how many, 0, 0, then SIDE_QUICK_MAX texts
// of SIDE_QUICK_TEXT characters, 0 padded. Without the key the radio has its own
#define SIDE_QUICK_KEY	0x7E08u
#define SIDE_QUICK_MAX	10u
#define SIDE_QUICK_TEXT	24u
#define SIDE_QUICK_LEN	(4u + SIDE_QUICK_MAX * SIDE_QUICK_TEXT)

extern const ui_scr_def_t ui_chats_screen, ui_chat_screen, ui_chat_to_screen, ui_chat_quick_screen,
	ui_chat_new_screen;
// ui_app.c's events: a DMR text message arrived (the newest in the inbox), the last one sent finished
void ui_chat_dmr_rx(void);
void ui_chat_dmr_sent(bool ok, bool confirmed);
// Every UI tick: the APRS messages in and our last one's ack
void ui_chat_poll(void);
uint16_t ui_chat_unread(void);
void ui_chat_reset(void);	// every chat gone (the simulator between tests)
void ui_chat_open_aprs(const char *call);	// APRS RADAR: a chat with this station by APRS
// The ID database (ui_svc_data.c): an ID's "CALL Name ...", a call sign's ID (0 none)
bool ui_svc_id_text(uint32_t id, char *out, size_t len);
uint32_t ui_svc_call_id(const char *call);
#endif
#endif
