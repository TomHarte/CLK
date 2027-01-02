//
//  Joystick.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 16/02/2021.
//  Copyright © 2021 Thomas Harte. All rights reserved.
//

#pragma once

#include "Inputs/Joystick.hpp"

#include <memory>
#include <vector>

namespace Apple::II {

class JoystickPair {
public:
	JoystickPair() {
		// Add a couple of joysticks.
		joysticks_.emplace_back(new Joystick);
		joysticks_.emplace_back(new Joystick);
	}

	class Joystick: public Inputs::ConcreteJoystick {
	public:
		Joystick() :
			ConcreteJoystick({
				Input(Input::Horizontal),
				Input(Input::Vertical),

				// The Apple II offers three buttons between two joysticks,
				// and the IIGS offers four.
				//
				// This emulator puts four buttons on each joystick and
				// combines them.
				Input(Input::Fire, 0),
				Input(Input::Fire, 1),
				Input(Input::Fire, 2),
				Input(Input::Fire, 3),
			}) {}

			void did_set_input(const Input &input, const float value) final {
				if(
					!input.info.control.index &&
					(input.type == Input::Type::Horizontal || input.type == Input::Type::Vertical)
				) {
					axes[input.type == Input::Type::Horizontal ? 0 : 1] = 1.0f - value;
				}
			}

			void did_set_input(const Input &input, const bool value) final {
				if(input.type == Input::Type::Fire && input.info.control.index < std::size(buttons)) {
					buttons[input.info.control.index] = value;
				}
			}

		bool buttons[4]{};
		float axes[2] = {0.5f, 0.5f};
	};

	inline bool button(const size_t index) {
		if(index == 3) {
			// The fourth button, if it exists, on both joysticks connects to the same port.
			return joystick(0)->buttons[3] || joystick(1)->buttons[3];
		}

		// The other joysticks are laid over each other in reversed order.
		return joystick(0)->buttons[index] || joystick(1)->buttons[2-index];
	}

	inline bool analogue_channel_is_discharged(const size_t channel) {
		const float position = 1.0f - static_cast<Joystick *>(joysticks_[channel >> 1].get())->axes[channel & 1];
		const float charge = analogue_charge_ + analogue_biases_[channel];
		return position < charge;
	}

	inline void update_charge(const float one_mhz_cycles = 1.0f) {
		// https://retrocomputing.stackexchange.com/questions/15093/how-do-i-read-the-position-of-an-apple-ii-joystick :
		//		"The charge time will vary between 2 and 3302 microseconds with ideal hardware".
		//
		// An Apple II is otherwise clocked at around 1,022,727 Mhz.
		//
		// Hence:
		static constexpr float CyclesToFullCharge = 3302.0f * 1.022'727f;

		analogue_charge_ = std::min(
			analogue_charge_ + one_mhz_cycles / CyclesToFullCharge,
			1.1f
		);
	}

	inline void access_c070() {
		// Permit analogue inputs that are currently discharged to begin a charge cycle.
		// Ensure those that were still charging retain that state.
		for(size_t c = 0; c < 4; ++c) {
			if(analogue_channel_is_discharged(c)) {
				analogue_biases_[c] = 0.0f;
			} else {
				analogue_biases_[c] += analogue_charge_;
			}
		}
		analogue_charge_ = 0.0f;
	}

	const std::vector<std::unique_ptr<Inputs::Joystick>> &get_joysticks() {
		return joysticks_;
	}

private:
	// On an Apple II, the programmer strobes 0xc070 and that causes each analogue input
	// to begin a charge and discharge cycle **if they are not already charging**.
	// The greater the analogue input, the faster they will charge and therefore the sooner
	// they will discharge.
	//
	// This emulator models that with analogue_charge_ being essentially the amount of time,
	// in charge threshold units, since 0xc070 was last strobed. But if any of the analogue
	// inputs were already partially charged then they gain a bias in analogue_biases_.
	//
	// It's a little indirect, but it means only having to increment the one value in the
	// main loop.
	float analogue_charge_ = 0.0f;
	float analogue_biases_[4]{};

	std::vector<std::unique_ptr<Inputs::Joystick>> joysticks_;

	inline Joystick *joystick(const size_t index) {
		return static_cast<Joystick *>(joysticks_[index].get());
	}
};

}
