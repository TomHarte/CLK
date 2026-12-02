//
//  CardDecoder.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 01/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "Card.hpp"

namespace Apple::II {

/*!
	Decodes IO addresses in the range 0xc090 to 0xd000 to: (i) the card they access; and (ii) the select line they signal.
	This is a partly stateful process per Apple's rules around the C8 region via IOSTRB.
*/
struct CardDecoder {
	static constexpr uint16_t NoActiveCard = 7;
	struct Access {
		uint16_t card;			// Numbered from 0 to 6 for the seven Apple slots, or equal to NoActiveCard.
		Card::Select select;
	};

	Access access(const uint16_t address) {
		Access result{
			.card = 0,
			.select = Apple::II::Card::None
		};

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
		} else if(address >= 0xc100) {
			/*
				Decode the area conventionally used by cards for ROMs:
					0xCn00 to 0xCnff: card n.

				This also sets the active card for the C8 region.
			*/
			active_card_ = result.card = (address - 0xc100) >> 8;
			result.select = Apple::II::Card::IO;
		} else {
			/*
				Decode the area conventionally used by cards for registers:
					C0n0 to C0nF: card n - 8.
			*/
			result.card = (address - 0xc090) >> 4;
			result.select = Apple::II::Card::Device;
		}

		return result;
	}

private:
	uint16_t active_card_ = NoActiveCard;
};

}
