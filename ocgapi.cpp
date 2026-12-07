/*
 * interface.cpp
 *
 *  Created on: 2010-5-2
 *      Author: Argon
 */
#include <cstdio>
#include <cstring>
#include <set>
#include "ocgapi.h"
#include "duel.h"
#include "card.h"
#include "group.h"
#include "effect.h"
#include "field.h"
#include "interpreter.h"
#include "buffer.h"

static uint32_t default_card_reader(uint32_t code, card_data* data) {
	return 0;
}
static uint32_t default_message_handler(intptr_t pduel, uint32_t message_type) {
	return 0;
}
static script_reader sreader = default_script_reader;
static card_reader creader = default_card_reader;
static message_handler mhandler = default_message_handler;
static uint8_t buffer[0x100000];
static std::set<duel*> duel_set;

void set_script_reader(script_reader f) {
	sreader = f;
}
void set_card_reader(card_reader f) {
	creader = f;
}
void set_message_handler(message_handler f) {
	mhandler = f;
}
uint8_t* read_script(const char* script_name, int* len) {
	return sreader(script_name, len);
}
uint32_t read_card(uint32_t code, card_data* data) {
	if (code == TEMP_CARD_ID) {
		data->clear();
		return 0;
	}
	return creader(code, data);
}
uint32_t handle_message(void* pduel, uint32_t message_type) {
	return mhandler((intptr_t)pduel, message_type);
}
uint8_t* default_script_reader(const char* script_name, int* slen) {
	FILE *fp;
	fp = std::fopen(script_name, "rb");
	if (!fp)
		return nullptr;
	size_t len = std::fread(buffer, 1, sizeof buffer, fp);
	std::fclose(fp);
	if (len >= sizeof buffer)
		return nullptr;
	*slen = (int)len;
	return buffer;
}
intptr_t create_duel(uint_fast32_t seed) {
	duel* pduel = new duel();
	duel_set.insert(pduel);
	pduel->random.seed(seed);
	pduel->rng_version = 1;
	return (intptr_t)pduel;
}
intptr_t create_duel_v2(uint32_t seed_sequence[]) {
	duel* pduel = new duel();
	duel_set.insert(pduel);
	pduel->random.seed(seed_sequence, SEED_COUNT);
	pduel->rng_version = 2;
	return (intptr_t)pduel;
}
void start_duel(intptr_t pduel, uint32_t options) {
	duel* pd = (duel*)pduel;
	uint16_t duel_rule = options >> 16;
	uint16_t duel_options = options & 0xffff;
	pd->game_field->core.duel_options |= duel_options;
	if (duel_rule >= 1 && duel_rule <= CURRENT_RULE)
		pd->game_field->core.duel_rule = duel_rule;
	else if(options & DUEL_OBSOLETE_RULING)		//provide backward compatibility with replay
		pd->game_field->core.duel_rule = 1;
	if (pd->game_field->core.duel_rule < 1 || pd->game_field->core.duel_rule > CURRENT_RULE)
		pd->game_field->core.duel_rule = CURRENT_RULE;
	if (pd->game_field->core.duel_rule == MASTER_RULE3) {
		pd->game_field->player[0].szone_size = 8;
		pd->game_field->player[1].szone_size = 8;
	}
	pd->game_field->core.shuffle_hand_check[0] = FALSE;
	pd->game_field->core.shuffle_hand_check[1] = FALSE;
	pd->game_field->core.shuffle_deck_check[0] = FALSE;
	pd->game_field->core.shuffle_deck_check[1] = FALSE;
	if(pd->game_field->player[0].start_count > 0)
		pd->game_field->draw(0, REASON_RULE, PLAYER_NONE, 0, pd->game_field->player[0].start_count);
	if(pd->game_field->player[1].start_count > 0)
		pd->game_field->draw(0, REASON_RULE, PLAYER_NONE, 1, pd->game_field->player[1].start_count);
	if(options & DUEL_TAG_MODE) {
		for(int i = 0; i < pd->game_field->player[0].start_count && pd->game_field->player[0].tag_list_main.size(); ++i) {
			card* pcard = pd->game_field->player[0].tag_list_main.back();
			pd->game_field->player[0].tag_list_main.pop_back();
			pd->game_field->player[0].tag_list_hand.push_back(pcard);
			pcard->current.controler = 0;
			pcard->current.location = LOCATION_HAND;
			pcard->current.sequence = (uint8_t)pd->game_field->player[0].tag_list_hand.size() - 1;
			pcard->current.position = POS_FACEDOWN;
		}
		for(int i = 0; i < pd->game_field->player[1].start_count && pd->game_field->player[1].tag_list_main.size(); ++i) {
			card* pcard = pd->game_field->player[1].tag_list_main.back();
			pd->game_field->player[1].tag_list_main.pop_back();
			pd->game_field->player[1].tag_list_hand.push_back(pcard);
			pcard->current.controler = 1;
			pcard->current.location = LOCATION_HAND;
			pcard->current.sequence = (uint8_t)pd->game_field->player[1].tag_list_hand.size() - 1;
			pcard->current.position = POS_FACEDOWN;
		}
	}
	pd->game_field->add_process(PROCESSOR_TURN, 0, 0, 0, 0, 0);
}
void end_duel(intptr_t pduel) {
	duel* pd = (duel*)pduel;
	if(duel_set.count(pd)) {
		duel_set.erase(pd);
		delete pd;
	}
}
void set_player_info(intptr_t pduel, int32_t playerid, int32_t lp, int32_t startcount, int32_t drawcount) {
	if (!check_playerid(playerid))
		return;
	duel* pd = (duel*)pduel;
	if(lp > 0)
		pd->game_field->player[playerid].lp = lp;
	if(startcount >= 0)
		pd->game_field->player[playerid].start_count = startcount;
	if(drawcount >= 0)
		pd->game_field->player[playerid].draw_count = drawcount;
}
void get_log_message(intptr_t pduel, char buf[]) {
	duel* pd = (duel*)pduel;
	std::memcpy(buf, pd->strbuffer, SIZE_LOG_BUFFER);
}
int32_t get_message(intptr_t pduel, uint8_t buf[]) {
	duel* pd = (duel*)pduel;
	int32_t len = pd->read_buffer(buf);
	pd->clear_buffer();
	return len;
}
uint64_t get_message_length(intptr_t pduel) {
	duel* pd = reinterpret_cast<duel*>(pduel);
	return pd->message_buffer.size();
}
uint32_t process(intptr_t pduel) {
	duel* pd = (duel*)pduel;
	uint32_t result = 0; 
	do {
		result = pd->game_field->process();
	} while ((result & PROCESSOR_BUFFER_LEN) == 0 && (result & PROCESSOR_FLAG) == 0);
	return result;
}
void new_card(intptr_t pduel, uint32_t code, uint8_t owner, uint8_t playerid, uint8_t location, uint8_t sequence, uint8_t position) {
	if (!check_playerid(owner) || !check_playerid(playerid))
		return;
	duel* ptduel = (duel*)pduel;
	if(ptduel->game_field->is_location_useable(playerid, location, sequence)) {
		card* pcard = ptduel->new_card(code);
		pcard->owner = owner;
		ptduel->game_field->add_card(playerid, pcard, location, sequence);
		pcard->current.position = position;
		if(!(location & LOCATION_ONFIELD) || (position & POS_FACEUP)) {
			pcard->enable_field_effect(true);
			ptduel->game_field->adjust_instant();
		} if(location & LOCATION_ONFIELD) {
			if(location == LOCATION_MZONE)
				pcard->set_status(STATUS_PROC_COMPLETE, TRUE);
		}
	}
}
void new_tag_card(intptr_t pduel, uint32_t code, uint8_t owner, uint8_t location) {
	duel* ptduel = (duel*)pduel;
	if(owner > 1 || !(location & (LOCATION_DECK | LOCATION_EXTRA)))
		return;
	card* pcard = ptduel->new_card(code);
	switch(location) {
	case LOCATION_DECK:
		ptduel->game_field->player[owner].tag_list_main.push_back(pcard);
		pcard->owner = owner;
		pcard->current.controler = owner;
		pcard->current.location = LOCATION_DECK;
		pcard->current.sequence = (uint8_t)ptduel->game_field->player[owner].tag_list_main.size() - 1;
		pcard->current.position = POS_FACEDOWN_DEFENSE;
		break;
	case LOCATION_EXTRA:
		ptduel->game_field->player[owner].tag_list_extra.push_back(pcard);
		pcard->owner = owner;
		pcard->current.controler = owner;
		pcard->current.location = LOCATION_EXTRA;
		pcard->current.sequence = (uint8_t)ptduel->game_field->player[owner].tag_list_extra.size() - 1;
		pcard->current.position = POS_FACEDOWN_DEFENSE;
		break;
	}
}
/**
* @brief Get card information.
* @param buf byte array or nullptr
* @return buffer length in bytes
*/
int32_t query_card(intptr_t pduel, uint8_t playerid, uint8_t location, uint8_t sequence, uint32_t query_flag, uint8_t buf[], int32_t use_cache) {
	if (!check_playerid(playerid))
		return LEN_FAIL;
	duel* ptduel = (duel*)pduel;
	card* pcard = nullptr;
	location &= 0x7f;
	if (location == LOCATION_MZONE || location == LOCATION_SZONE)
		pcard = ptduel->game_field->get_field_card(playerid, location, sequence);
	else {
		auto ptr = ptduel->game_field->get_field_vector(playerid, location);
		if(!ptr)
			return LEN_FAIL;
		auto& lst = *ptr;
		if (sequence >= lst.size())
			return LEN_FAIL;
		pcard = lst[sequence];
	}
	if (!buf) {
		if (pcard) {
			return pcard->get_infos_size();
		}
		return LEN_EMPTY;
	}
	if (pcard) {
		return pcard->get_infos(buf, query_flag, use_cache);
	}
	buffer_write<int32_t>(buf, LEN_EMPTY);
	return LEN_EMPTY;
}
int32_t query_field_count(intptr_t pduel, uint8_t playerid, uint8_t location) {
	duel* ptduel = (duel*)pduel;
	if (!check_playerid(playerid))
		return 0;
	auto& player = ptduel->game_field->player[playerid];
	if(location == LOCATION_HAND)
		return (int32_t)player.list_hand.size();
	if(location == LOCATION_GRAVE)
		return (int32_t)player.list_grave.size();
	if(location == LOCATION_REMOVED)
		return (int32_t)player.list_remove.size();
	if(location == LOCATION_EXTRA)
		return (int32_t)player.list_extra.size();
	if(location == LOCATION_DECK)
		return (int32_t)player.list_main.size();
	if(location == LOCATION_MZONE) {
		int32_t count = 0;
		for(auto& pcard : player.list_mzone)
			if(pcard)
				++count;
		return count;
	}
	if(location == LOCATION_SZONE) {
		int32_t count = 0;
		for(auto& pcard : player.list_szone)
			if(pcard)
				++count;
		return count;
	}
	return 0;
}
int32_t query_field_card(intptr_t pduel, uint8_t playerid, uint8_t location, uint32_t query_flag, uint8_t buf[], int32_t use_cache) {
	duel* ptduel = (duel*)pduel;
	auto* lst = ptduel->game_field->get_field_vector(playerid, location);
	if (!lst)
		return LEN_FAIL;
	if (!buf) {
		size_t result = 0;
		if (location == LOCATION_MZONE || location == LOCATION_SZONE) {
			for (const auto& pcard : *lst) {
				if (pcard) {
					result += pcard->get_infos_size();
				}
				else {
					result += LEN_EMPTY;
				}
			}
			return result;
		}
		for (const auto& pcard : *lst) {
			result += pcard->get_infos_size();
		}
		return result;
	}
	uint8_t* p = buf;
	if (location == LOCATION_MZONE || location == LOCATION_SZONE) {
		for (const auto& pcard : *lst) {
			if (pcard) {
				int32_t clen = pcard->get_infos(p, query_flag, use_cache);
				p += clen;
			}
			else {
				buffer_write<int32_t>(p, LEN_EMPTY);
			}
		}
		return static_cast<int32_t>(p - buf);
	}
	for (const auto& pcard : *lst) {
		int32_t clen = pcard->get_infos(p, query_flag, use_cache);
		p += clen;
	}
	return static_cast<int32_t>(p - buf);
}
int32_t query_field_info(intptr_t pduel, uint8_t buf[]) {
	duel* ptduel = (duel*)pduel;
	if (!buf) {
		size_t result = 2;
		for (const auto& player : ptduel->game_field->player) {
			result += sizeof(int32_t) + 6;
			for (const auto& pcard : player.list_mzone)
				result += (pcard ? 3 : 1);
			for (const auto& pcard : player.list_szone)
				result += (pcard ? 2 : 1);
		}
		result += 1;
		result += ptduel->game_field->core.current_chain.size() * (3 * sizeof(uint32_t) + 3);
		return result;
	}
	uint8_t* p = buf;
	buffer_write<uint8_t>(p, MSG_RELOAD_FIELD);
	buffer_write<uint8_t>(p, ptduel->game_field->core.duel_rule);
	for(const auto& player : ptduel->game_field->player) {
		buffer_write<int32_t>(p, player.lp);
		for(const auto& pcard : player.list_mzone) {
			if(pcard) {
				buffer_write<uint8_t>(p, 1);
				buffer_write<uint8_t>(p, pcard->current.position);
				buffer_write<uint8_t>(p, pcard->xyz_materials.size());
			} else {
				buffer_write<uint8_t>(p, 0);
			}
		}
		for(const auto& pcard : player.list_szone) {
			if(pcard) {
				buffer_write<uint8_t>(p, 1);
				buffer_write<uint8_t>(p, pcard->current.position);
			} else {
				buffer_write<uint8_t>(p, 0);
			}
		}
		buffer_write<uint8_t>(p, player.list_main.size());
		buffer_write<uint8_t>(p, player.list_hand.size());
		buffer_write<uint8_t>(p, player.list_grave.size());
		buffer_write<uint8_t>(p, player.list_remove.size());
		buffer_write<uint8_t>(p, player.list_extra.size());
		buffer_write<uint8_t>(p, player.extra_p_count);
	}
	buffer_write<uint8_t>(p, ptduel->game_field->core.current_chain.size());
	for(const auto& ch : ptduel->game_field->core.current_chain) {
		effect* peffect = ch.triggering_effect;
		buffer_write<uint32_t>(p, peffect->get_handler()->data.code);
		buffer_write<uint32_t>(p, peffect->get_handler()->get_info_location());
		buffer_write<uint8_t>(p, ch.triggering_controler);
		buffer_write<uint8_t>(p, ch.triggering_location);
		buffer_write<uint8_t>(p, ch.triggering_sequence);
		buffer_write<uint32_t>(p, peffect->description);
	}
	return (int32_t)(p - buf);
}
void set_responsei(intptr_t pduel, int32_t value) {
	((duel*)pduel)->set_responsei(value);
}
void set_responseb(intptr_t pduel, uint8_t buf[]) {
	((duel*)pduel)->set_responseb(buf);
}
int32_t preload_script(intptr_t pduel, const char* script_name) {
	return ((duel*)pduel)->lua->load_script(script_name);
}
