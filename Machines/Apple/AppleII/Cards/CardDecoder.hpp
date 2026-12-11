//
//  CardDecoder.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 01/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "Card.hpp"

#include <cassert>

namespace Apple::II {

static constexpr uint16_t NoActiveCard = 0;

/*!
	Decodes IO addresses in the range 0xc090 to 0xd000 to: (i) the card they access; and (ii) the select line they signal.
	This is a partly stateful process per Apple's rules around the C8 region via IOSTRB.
*/
template <bool check_enabled>
struct CardDecoder {
	struct Access {
		uint16_t card;			// Numbered from 1 to 7 for the seven Apple slots, or equal to NoActiveCard.
		Card::Select select;
	};

	Access access(const uint16_t address, const uint8_t enabled = 0xff) {
		assert(address >= 0xc090 && address < 0xd000);

		Access result;

		//
		// C800+: this is the area owned by IOSTRB and will map to any card that is currently active
		// **regardless of whether it has been disabled in the meantime**.
		//
		if(address >= 0xc800) {
			/*
				Decode the 2kb area used for additional ROMs.
				This is shared by all cards.
			*/
			result.card = active_card_;
			result.select = Apple::II::Card::C8Region;

			// An access to $cfff will disable the active card.
			if(address == 0xcfff) {
				active_card_ = NoActiveCard;
			}

			return result;
		}

		if(address >= 0xc100) {
			/*
				Decode the area conventionally used by cards for ROMs:
					0xCn00 to 0xCnff: card n.

				This also sets the active card for the C8 region.
			*/
			result.card = (address - 0xc000) >> 8;

			if(!(enabled & (1 << result.card))) {
				return Access{
					.card = NoActiveCard,
					.select = Card::Select::None,
				};
			}
			active_card_ = result.card;
			result.select = Apple::II::Card::IO;
		} else {
			/*
				Decode the area conventionally used by cards for registers:
					C0n0 to C0nF: card n - 8.
			*/
			result.card = (address - 0xc080) >> 4;
			if(!(enabled & (1 << result.card))) {
				return Access{
					.card = NoActiveCard,
					.select = Card::Select::None,
				};
			}
			result.select = Apple::II::Card::Device;
		}

		return result;
	}

private:
	uint16_t active_card_ = NoActiveCard;
};

}
