//
//  ADB.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 31/10/2020.
//  Copyright © 2020 Thomas Harte. All rights reserved.
//

#include "ADB.hpp"

#include "InstructionSets/M50740/Parser.hpp"
#include "InstructionSets/Disassembler.hpp"

#include "Outputs/Log.hpp"

using namespace Apple::IIgs::ADB;

namespace {

// Flags affecting the CPU-visible status register.
struct CPUFlags {
	static constexpr uint8_t MouseDataFull = 0x80;
	static constexpr uint8_t MouseInterruptEnabled = 0x40;
	static constexpr uint8_t CommandDataIsValid = 0x20;
	static constexpr uint8_t CommandDataInterruptEnabled = 0x10;
	static constexpr uint8_t KeyboardDataFull = 0x08;
	static constexpr uint8_t KeyboardDataInterruptEnabled = 0x04;
	static constexpr uint8_t MouseXIsAvailable = 0x02;
	static constexpr uint8_t CommandRegisterFull = 0x01;
};

// Flags affecting the microcontroller-visible register.
struct MicrocontrollerFlags {
	static constexpr uint8_t CommandRegisterFull = 0x40;
};

using Logger = Log::Logger<Log::Source::ADBGLU>;

}

GLU::GLU() :
	executor_(*this),
	bus_(HalfCycles(1'789'772)),
	controller_id_(bus_.add_device()),
	mouse_(bus_),
	keyboard_(bus_) {}

// MARK: - External interface.

uint8_t GLU::get_keyboard_data() const {
	// The classic Apple II serial keyboard register:
	// b7:		key strobe.
	// b6–b0:	ASCII code.
	return (registers_[0] & 0x7f) | ((status_ & CPUFlags::KeyboardDataFull) ? 0x80 : 0x00);
}

void GLU::clear_key_strobe() {
	// Clears the key strobe of the classic Apple II serial keyboard register.
	status_ &= ~CPUFlags::KeyboardDataFull;
}

uint8_t GLU::get_any_key_down() const {
	// The Apple IIe check-for-any-key-down bit.
	return registers_[5];
}

uint8_t GLU::get_mouse_data() {
	// Alternates between returning x and y values.
	//
	// b7:		1 = button is up; 0 = button is down.
	// b6:		delta sign bit; 1 = negative.
	// b5–b0:	mouse delta.

	const uint8_t result = registers_[visible_mouse_register_];
	if(visible_mouse_register_ == 3) {
		status_ &= ~CPUFlags::MouseDataFull;
	}

	// Spelt out at tedious length because Clang has trust issues.
	static constexpr int first_register = 2;
	static constexpr int second_register = 3;
	static constexpr int flip_mask = first_register ^ second_register;
	visible_mouse_register_ ^= flip_mask;
	return result;
}

uint8_t GLU::get_modifier_status() const {
	// b7:		1 = command key pressed; 0 = not.
	// b6:		option key.
	// b5:		1 = modifier key latch has been updated, no key has been pressed; 0 = not.
	// b4:		any numeric keypad key.
	// b3:		a key is down.
	// b2:		caps lock is pressed.
	// b1:		control key.
	// b0:		shift key.
	return registers_[6];
}

uint8_t GLU::get_data() {
	// b0–2:	number of data bytes to be returned.
	// b3:		1 = a valid service request is pending; 0 = no request pending.
	// b4:		1 = control, command and delete keys have been pressed simultaneously; 0 = they haven't.
	// b5:		1 = control, command and reset have all been pressed together; 0 = they haven't.
	// b6:		1 = ADB controller encountered an error and reset itself; 0 = no error.
	// b7:		1 = ADB has received a response from the addressed ADB device; 0 = no respone.
	status_ &= ~CPUFlags::CommandDataIsValid;
	return registers_[7];
}

uint8_t GLU::get_status() const {
	// b7:	1 = mouse data register is full; 0 = empty.
	// b6:	1 = mouse interrupt is enabled.
	// b5:	1 = command/data has valid data.
	// b4:	1 = command/data interrupt is enabled.
	// b3:	1 = keyboard data is full.
	// b2:	1 = keyboard data interrupt is enabled.
	// b1:	1 = mouse x-data is available; 0 = y.
	// b0:	1 = command register is full (set when command is written); 0 = empty (cleared when data is read).
	return status_ | ((visible_mouse_register_ == 2) ? 0 : CPUFlags::MouseXIsAvailable);
}

bool GLU::interrupt() const {
	return (status_ & (status_ >> 1)) & 0b01010100;
}

void GLU::set_status(const uint8_t status) {
	// This permits only the interrupt flags to be set.
	static constexpr uint8_t interrupt_flags =
		CPUFlags::MouseInterruptEnabled |
		CPUFlags::CommandDataInterruptEnabled |
		CPUFlags::KeyboardDataInterruptEnabled;
	status_ = (status_ & ~interrupt_flags) | (status & interrupt_flags);
}

void GLU::set_command(const uint8_t command) {
	registers_[1] = command;
	registers_[4] |= MicrocontrollerFlags::CommandRegisterFull;
	status_ |= CPUFlags::CommandRegisterFull;
}

// MARK: - Setup and run.

void GLU::set_microcontroller_rom(const std::vector<uint8_t> &rom) {
	executor_.set_rom(rom);
}

void GLU::run_for(Cycles cycles) {
	executor_.run_for(cycles);
}

// MARK: - M50470 port handler

void GLU::set_port_output(const int port, const uint8_t value) {
	switch(port) {
		case 0:
			register_latch_ = value;
		break;
		case 1:
//			printf("Keyboard write: %02x???\n", value);
		break;
		case 2: {
			register_address_ = value & 0xf;

			//
			// Per Neil Parker's Inside the Apple IIGS ADB Controller http://nparker.llx.com/a2/adb.html#external:
			//
			//		The protocol for reading an ADB GLU register is as follows:
			//
			//		1. Put the register number of the ADB GLU register in port P2 bits 0-3.
			//		2. Clear bit 4 of port P2, read the data from P0, and set bit 4 of P0.
			//
			//		The protocol for writing a GLU register is similar:
			//
			//		1. Write the register number to port P2 bits 0-3.
			//		2. Write the data to port P0.
			//		3. Configure port P0 for output by writing $FF to $E1.
			//		4. Clear bit 4 of P2, and immediately set it again.
			//		5. Configure port P0 for input by writing 0 to $E1.
			//
			// The below focusses on that bit 4 of P2, treating the act of reading or writing
			// as occurring atomiclly upon the falling edge.
			//
			// This obviously isn't accurate — e.g. there'd be no need to set bit 4 again after a read if this really
			// were a triggered atomic action — but it's equally as accurate as any other guess I might make from
			// that documentation.
			//
			const bool strobe = value & 0x10;
			if(strobe != register_strobe_) {
				register_strobe_ = strobe;

				if(!register_strobe_) {
					if(executor_.get_output_mask(0)) {
						registers_[register_address_] = register_latch_;
						switch(register_address_) {
							default: break;
							case 0:		status_ |= CPUFlags::KeyboardDataFull;		break;
							case 2:
							case 3:
								status_ |= CPUFlags::MouseDataFull;
								visible_mouse_register_ = 2;
							break;
							case 7:		status_ |= CPUFlags::CommandDataIsValid;	break;
						}
					} else {
						register_latch_ = registers_[register_address_];
						switch(register_address_) {
							default: break;
							case 1:
								registers_[4] &= ~MicrocontrollerFlags::CommandRegisterFull;
								status_ &= ~CPUFlags::CommandRegisterFull;
							break;
						}
					}
				}
			}
		} break;
		case 3:
			if(modifier_state_ != (value & 0x30)) {
				modifier_state_ = value & 0x30;
				Logger::info().append("Modifier state: %02x", modifier_state_);
			}

			// Output is inverted respective to input; the microcontroller
			// sets a value of '1' in order to pull the ADB bus low.
			bus_.set_device_output(controller_id_, !(value & 0x08));
		break;

		default: __builtin_unreachable();
	}
}

bool GLU::get_command_button() const {
	return modifier_state_ & 0x20;
}

bool GLU::get_option_button() const {
	return modifier_state_ & 0x10;
}

uint8_t GLU::get_port_input(const int port) {
	switch(port) {
		case 0:	return register_latch_;
		case 1:
//			printf("IIe keyboard read\n");
		return 0x06;
		case 2:
//			printf("ADB data line input, etc\n");
		return bus_.get_state() ? 0x80 : 0x00;
		case 3:
//			printf("ADB data line output, etc\n");
		return 0x00;

		default: __builtin_unreachable();
	}
	return 0xff;
}

void GLU::run_ports_for(const Cycles cycles) {
	bus_.run_for(cycles);
}

void GLU::set_vertical_blank(const bool is_blank) {
	vertical_blank_ = is_blank;
	executor_.set_interrupt_line(is_blank);
}
