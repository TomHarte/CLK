//
//  SZX.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 26/04/2021.
//  Copyright © 2021 Thomas Harte. All rights reserved.
//

#include "SZX.hpp"

#include "Storage/FileHolder.hpp"

#include "Analyser/Static/ZXSpectrum/Target.hpp"
#include "Machines/Sinclair/ZXSpectrum/State.hpp"
#include "Outputs/Log.hpp"

#include <algorithm>
#include <zlib.h>

using namespace Storage::State;

namespace {
constexpr uint32_t block(const char *str) {
	return uint32_t(str[0] | (str[1] << 8) | (str[2] << 16) | (str[3] << 24));
}
using Logger = Log::Logger<Log::Source::SZX>;
}

std::unique_ptr<Analyser::Static::Target> SZX::load(const std::filesystem::path &path) {
	FileHolder file(path);

	// Construct a target with a Spectrum state.
	using Target = Analyser::Static::ZXSpectrum::Target;
	auto result = std::make_unique<Target>();
	auto *const state = new Sinclair::ZXSpectrum::State();
	result->state = std::unique_ptr<Reflection::Struct>(state);

	// Check signature and major version number.
	if(!file.check_signature<SignatureType::String>("ZXST")) {
		return nullptr;
	}
	const uint8_t major_version = file.get();
	[[maybe_unused]] const uint8_t minor_version = file.get();
	if(major_version > 1) {
		return nullptr;
	}

	// Check for a supported machine type.
	const uint8_t machine_type = file.get();
	switch(machine_type) {
		default: return nullptr;

		case 0:		result->model = Target::Model::SixteenK;		break;
		case 1:		result->model = Target::Model::FortyEightK;		break;
		case 2:		result->model = Target::Model::OneTwoEightK;	break;
		case 3:		result->model = Target::Model::Plus2;			break;
		case 4:		result->model = Target::Model::Plus2a;			break;
		case 5:		result->model = Target::Model::Plus3;			break;
	}

	// Consequential upon selected machine...
	switch(result->model) {
		case Target::Model::SixteenK:		state->ram.resize(16 * 1024);	break;
		case Target::Model::FortyEightK:	state->ram.resize(48 * 1024);	break;
		default:
			state->ram.resize(128 * 1024);
		break;
	}

	const uint8_t file_flags = file.get();
	[[maybe_unused]] const bool uses_late_timings = file_flags & 1;

	// Now parse all included blocks.
	using FileUtils::LittleEndian::get;
	while(true) {
		const auto blockID = get<uint32_t>(file);
		const auto size = get<uint32_t>(file);
		if(file.eof()) break;
		const auto location = file.tell();

		switch(blockID) {
			default:
				Logger::info().append("Unhandled block %c%c%c%c", char(blockID), char(blockID >> 8), char(blockID >> 16), char(blockID >> 24));
			break;

			// ZXSTZ80REGS
			case block("Z80R"): {
				state->z80.registers.flags = file.get();
				state->z80.registers.a = file.get();

				state->z80.registers.bc = get<uint16_t>(file);
				state->z80.registers.de = get<uint16_t>(file);
				state->z80.registers.hl = get<uint16_t>(file);

				state->z80.registers.af_dash = get<uint16_t>(file);
				state->z80.registers.bc_dash = get<uint16_t>(file);
				state->z80.registers.de_dash = get<uint16_t>(file);
				state->z80.registers.hl_dash = get<uint16_t>(file);

				state->z80.registers.ix = get<uint16_t>(file);
				state->z80.registers.iy = get<uint16_t>(file);
				state->z80.registers.stack_pointer = get<uint16_t>(file);
				state->z80.registers.program_counter = get<uint16_t>(file);

				const uint8_t i = file.get();
				const uint8_t r = file.get();
				state->z80.registers.ir = uint16_t((i << 8) | r);

				state->z80.registers.iff1 = file.get();
				state->z80.registers.iff2 = file.get();
				state->z80.registers.interrupt_mode = file.get();

				state->video.half_cycles_since_interrupt = int(get<uint32_t>(file)) * 2;

				// SZX includes a count of remaining cycles that interrupt should be asserted for
				// because it supports hardware that might cause an interrupt other than the display.
				// This emulator doesn't, so this field can be ignored.
				[[maybe_unused]] uint8_t remaining_interrupt_cycles = file.get();

				const uint8_t flags = file.get();
				state->z80.execution_state.is_halted = flags & 2;
				// TODO: bit 0 indicates that the last instruction was an EI, or an invalid
				// DD or FD. I assume I'm supposed to use that to conclude an interrupt
				// verdict but I'm unclear what the effect of an invalid DD or FD is so
				// have not yet implemented this.

				state->z80.registers.memptr = get<uint16_t>(file);
			} break;

			// ZXSTAYBLOCK
			case block("AY\0\0"): {
				// This applies to 48kb machines with AY boxes only. This emulator
				// doesn't currently support those.
				[[maybe_unused]] const uint8_t interface_type = file.get();

				state->ay.selected_register = file.get();
				file.read(state->ay.registers, 16);
			} break;

			// ZXSTRAMPAGE
			case block("RAMP"): {
				const uint16_t flags = get<uint16_t>(file);
				const uint8_t page = file.get();

				std::vector<uint8_t> contents;
				if(flags & 1) {
					// ZLib compression is applied.
					contents.resize(16 * 1024);
					const std::vector<uint8_t> source = file.read(size - 3);

					uLongf output_length;
					const auto result = uncompress(contents.data(), &output_length, source.data(), source.size());
					if(result != Z_OK || output_length != contents.size()) {
						break;
					}
				} else {
					// Data is raw.
					contents = file.read(16 * 1024);
				}

				switch(result->model) {
					case Target::Model::SixteenK:
					case Target::Model::FortyEightK: {
						size_t address = 0;
						switch(page) {
							default: break;
							case 5: address = 0x4000;	break;
							case 2: address = 0x8000;	break;
							case 0: address = 0xc000;	break;
						}

						// RAM starts at 0x4000 so the selected address above, which is within the CPU-visible
						// memory map, is off by 0x4000. Given that `contents` is guaranteed to be 0x4000 in size,
						// that **coincidentally** makes `address` the _ending_ address.
						if(address >= 0x4000 && address <= state->ram.size()) {
							std::copy(contents.begin(), contents.end(), &state->ram[address - 0x4000]);
						}
					} break;

					default:
						if(page < 8) {
							std::copy(contents.begin(), contents.end(), &state->ram[page * 0x4000]);
						}
					break;
				}
			} break;

			// ZXSTSPECREGS
			case block("SPCR"): {
				state->video.border_colour = file.get();
				state->last_7ffd = file.get();
				state->last_1ffd = file.get();

				// TODO: use last write to FE, at least.
			} break;
		}

		// Advance to the next block.
		file.seek(location + size, Whence::SET);
	}

	return result;
}
