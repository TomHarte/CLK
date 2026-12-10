//
//  Keyboard.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 13/02/2021.
//  Copyright © 2021 Thomas Harte. All rights reserved.
//

#include "Keyboard.hpp"

#include <optional>

using namespace Apple::ADB;

Keyboard::Keyboard(Bus &bus) : ReactiveDevice(bus, 2, 2) {}

void Keyboard::perform_command(const Command &command) {
	switch(command.type) {
		case Command::Type::Reset:
			modifiers_ = 0xffff;
			[[fallthrough]];
		case Command::Type::Flush: {
			std::lock_guard lock_guard(keys_mutex_);
			pending_events_.clear();
		} break;

		case Command::Type::Talk:
			switch(command.reg) {
				case 0: {
					// Post up to two key events.
					std::lock_guard lock_guard(keys_mutex_);

					// Two bytes are required; I couldn't find a first-party source on what to do
					// with only a single keypress but TMK seems to pad with all 1s.
					if(pending_events_.empty()) {
						post_response({0xff, 0xff});
					} else if(pending_events_.size() == 1) {
						post_response({pending_events_[0], 0xff});
						pending_events_.clear();
					} else {
						post_response({pending_events_[0], pending_events_[1]});
						pending_events_.erase(pending_events_.begin(), pending_events_.begin()+2);
					}
				} break;

				case 2: {
					std::lock_guard lock_guard(keys_mutex_);
					post_response({uint8_t(modifiers_ >> 8), uint8_t(modifiers_)});
				} break;

				default: break;
			}
		break;

		case Command::Type::Listen:
			// If a listen is incoming for register 2, prepare to capture LED statuses.
			if(command.reg == 2) {
				receive_bytes(2);
			}
		break;


		default: break;
	}
}

void Keyboard::did_receive_data(const Command &, const std::vector<uint8_t> &data) {
	// This must be a register 2 listen; update the LED statuses.
	// TODO: and possibly display these.
	modifiers_ = (modifiers_ & 0xfff8) | (data[1] & 7);
}

bool Keyboard::set_key_pressed(Key key, const bool is_pressed) {
	std::lock_guard lock_guard(keys_mutex_);
	if(pressed_keys_[size_t(key)] == is_pressed) {
		return true;
	}

	// Non-extended keyboards don't differentiate left and right shifts or
	// provide other extended keys. Map those downward here where possible
	if(!is_extended_) {
		const auto new_key = [&]() -> std::optional<Key> {
			switch(key) {
				case Key::RightShift:	return Key::LeftShift;
				case Key::RightControl:	return Key::LeftControl;
				case Key::RightOption:	return Key::LeftOption;

				default:
					if(int(key) <= 0x5d) {
						return key;
					}
					return {};
			}
		} ();

		// Ignore all keys that didn't map downward.
		if(!new_key.has_value()) {
			return false;
		}

		// Otherwise accept.
		key = *new_key;
	}

	// ADB keyboard events: low 7 bits are a key code;
	// bit 7 is either 0 for pressed or 1 for released.
	pending_events_.push_back(uint8_t(key) | (is_pressed ? 0x00 : 0x80));
	pressed_keys_[size_t(key)] = is_pressed;

	// Track modifier state also.

	/*
		In all cases below: 0 = pressed/on; 1 = released/off.

		b15:	None (reserved)
		b14:	Delete
		b13:	Caps lock
		b12:	Reset
		b11:	Control
		b10:	Shift
		b9:		Option
		b8:		Command

		-- From here onwards, available only on the extended keyboard.

		b7:		Num lock/clear
		b6:		Scroll lock
		b5–3:	None (reserved)
		b2:		Scroll Lock LED
		b1:		Caps Lock LED
		b0:		Num Lock LED
	*/

	const auto set_modifier_bit = [&](const uint16_t x) {
		modifiers_ = (modifiers_ & ~x) | (is_pressed ? 0 : x);
	};
	const auto toggle_modifier_bit = [&](const uint16_t x) {
		if(is_pressed) modifiers_ ^= x;
	};

	switch(key) {
		default: break;
		case Key::Delete:	set_modifier_bit(0x4000);		break;
		case Key::CapsLock:	toggle_modifier_bit(0x2000);	break;
		case Key::Power:	set_modifier_bit(0x1000);		break;

		case Key::LeftControl:
		case Key::RightControl:
			set_modifier_bit(0x0800);
		break;

		case Key::LeftShift:
		case Key::RightShift:
			set_modifier_bit(0x0400);
		break;

		case Key::LeftOption:
		case Key::RightOption:
			set_modifier_bit(0x0200);
		break;

		case Key::Command:
			set_modifier_bit(0x0100);
		break;

		case Key::KeypadClear:	toggle_modifier_bit(0x0080);	break;
		case Key::Help:			toggle_modifier_bit(0x0040);	break;
	}

	// Ensure service occurs.
	post_service_request();
	return true;
}

uint8_t Keyboard::posit_device_handler_id(const uint8_t id) {
	// Support IDs 1 and 2, indicating whether this currently acts
	// as an extended keyboard.
	switch(id) {
		case 2:
		case 3:
			is_extended_ = id == 3;
		return id;

		default: return is_extended_ ? 3 : 2;
	}
}

void Keyboard::clear_all_keys() {
	// For all keys currently marked as down, enqueue key-up actions.
	std::lock_guard lock_guard(keys_mutex_);
	const auto events_before = pending_events_.size();
	for(size_t key = 0; key < pressed_keys_.size(); key++) {
		if(pressed_keys_[key]) {
			pending_events_.push_back(0x80 | uint8_t(key));
			pressed_keys_[key] = false;
		}
	}
	if(pending_events_.size() != events_before) {
		post_service_request();
	}

	// Mark all modifiers as released.
	modifiers_ |= 0xfff8;
}

// MARK: - KeyboardMapper

uint16_t KeyboardMapper::mapped_key_for_key(const Inputs::Keyboard::Key key) const {
	using Key = Inputs::Keyboard::Key;
	using ADBKey = Apple::ADB::Key;
	switch(key) {
		default: return MachineTypes::MappedKeyboardMachine::KeyNotMapped;

#define Bind(x, y)		case Key::x: return uint16_t(ADBKey::y)
#define BindDirect(x)	Bind(x, x)

		BindDirect(BackTick);
		BindDirect(k1);	BindDirect(k2);	BindDirect(k3);	BindDirect(k4);	BindDirect(k5);
		BindDirect(k6);	BindDirect(k7);	BindDirect(k8);	BindDirect(k9);	BindDirect(k0);

		BindDirect(Help);
		BindDirect(Home);
		BindDirect(PageUp);
		BindDirect(Delete);
		BindDirect(End);
		BindDirect(PageDown);

		BindDirect(Escape);
		BindDirect(Hyphen);
		BindDirect(Equals);
		BindDirect(Backspace);
		BindDirect(Tab);

		BindDirect(F1);		BindDirect(F2);		BindDirect(F3);		BindDirect(F4);
		BindDirect(F5);		BindDirect(F6);		BindDirect(F7);		BindDirect(F8);
		BindDirect(F9);		BindDirect(F10);	BindDirect(F11);	BindDirect(F12);

		BindDirect(Q);	BindDirect(W);	BindDirect(E);	BindDirect(R);
		BindDirect(T);	BindDirect(Y);	BindDirect(U);	BindDirect(I);
		BindDirect(O);	BindDirect(P);	BindDirect(A);	BindDirect(S);
		BindDirect(D);	BindDirect(F);	BindDirect(G);	BindDirect(H);
		BindDirect(J);	BindDirect(K);	BindDirect(L);	BindDirect(Z);
		BindDirect(X);	BindDirect(C);	BindDirect(V);	BindDirect(B);
		BindDirect(N);	BindDirect(M);

		BindDirect(OpenSquareBracket);
		BindDirect(CloseSquareBracket);
		BindDirect(Semicolon);
		BindDirect(Quote);
		BindDirect(Comma);
		BindDirect(FullStop);
		BindDirect(ForwardSlash);

		BindDirect(CapsLock);
		BindDirect(LeftShift);		BindDirect(RightShift);
		BindDirect(LeftControl);	BindDirect(RightControl);
		BindDirect(LeftOption);		BindDirect(RightOption);
		Bind(LeftMeta, Command);	Bind(RightMeta, Command);

		BindDirect(Space);
		BindDirect(Backslash);
		Bind(Enter, Return);

		BindDirect(Left);	BindDirect(Right);
		BindDirect(Up);		BindDirect(Down);

		Bind(KeypadDelete, KeypadClear);
		BindDirect(KeypadEquals);
		BindDirect(KeypadSlash);
		BindDirect(KeypadAsterisk);
		BindDirect(KeypadMinus);
		BindDirect(KeypadPlus);
		BindDirect(KeypadEnter);
		BindDirect(KeypadDecimalPoint);

		BindDirect(Keypad9);
		BindDirect(Keypad8);
		BindDirect(Keypad7);
		BindDirect(Keypad6);
		BindDirect(Keypad5);
		BindDirect(Keypad4);
		BindDirect(Keypad3);
		BindDirect(Keypad2);
		BindDirect(Keypad1);
		BindDirect(Keypad0);

		// Leaving unmapped:
		//	Power, F13, F14, F15

#undef BindDirect
#undef Bind
	}
}
