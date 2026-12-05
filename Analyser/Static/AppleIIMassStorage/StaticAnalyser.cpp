//
//  StaticAnalyser.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 04/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#include "StaticAnalyser.hpp"

#include "Analyser/Static/AppleII/Target.hpp"
#include "Analyser/Static/AppleIIgs/Target.hpp"

#include <cstdint>
#include <set>

namespace {

struct BlockRange {
	size_t start;
	size_t length;
};

std::optional<BlockRange> prodos_volume(const Storage::MassStorage::MassStorageDevice &device) {
	if(device.get_block_size() != 512) {
		return std::nullopt;
	}

	const auto read32 = [&](const uint8_t *start) {
		// All big endian.
		return uint32_t(
			(start[0] << 24) |
			(start[1] << 16) |
			(start[2] << 8) |
			start[3]
		);
	};

	// Check for a standard Pro-DOS boot block at the front. If so then the device is only a Pro-DOS
	// volume with no partition map, which real hardware can accept.
	const auto block0 = device.get_block(0);
	const auto word0 = read32(&block0[0]);
	if(read32(&block0[0]) == 0x0138b003) {
		return BlockRange{
			.start = 0,
			.length = device.get_number_of_blocks()
		};
	}

	// Confirm that this looks like an Apple Partition Map via the 'ER' signature.
	if((word0 >> 16) != 0x4552) {
		return std::nullopt;
	}

	// Search forward for a PRODOS partition.
	for(size_t block = 1;;) {
		const auto entry = device.get_block(block);
		++block;
		if(entry.empty()) {
			return std::nullopt;
		}

		const auto signature = read32(&entry[0]);
		if((signature >> 16) != 0x504d) {
			return std::nullopt;
		}

		const auto full_type = std::string_view(reinterpret_cast<const char *>(&entry[48]), 32);
		const auto final_char = std::find_if(
			full_type.rbegin(), full_type.rend(), [](const char c) {
				return c != 0;
			}
		);
		const auto type = std::string_view(
			full_type.begin(),
			full_type.size() - size_t(final_char - full_type.rbegin())
		);
		if(type != "Apple_PRODOS") {
			continue;
		}

		return BlockRange{
			.start = read32(&entry[8]),
			.length = read32(&entry[12])
		};
	}

	return std::nullopt;
}

struct FileNotes {
	std::set<uint8_t> types;
	bool forked = false;
};

FileNotes scan_files(
	const Storage::MassStorage::MassStorageDevice &device,
	const BlockRange volume_range,
	const uint16_t directory = 2
) {
	FileNotes result;

	uint16_t next = directory;
	while(next) {
		// Grab directory block.
		const auto block = device.get_block(next  + volume_range.start);
		if(block.empty()) {
			break;
		}
		next = uint16_t((block[1] << 8) | block[0]);

		// Parse all contents, recursing on directories but otherwise accumulating
		// file types.
		size_t offset = 4;

		while(offset < 512) {
			const uint8_t *const entry = &block[offset];
			offset += 39;

			const uint8_t type = entry[0] >> 4;
			switch(type) {
				default:
				break;

				case 0xd: {
					// Subdirectory. Recurse.
					const auto key = uint16_t((entry[0x12] << 8) | entry[0x11]);
					const auto subnotes = scan_files(
						device,
						volume_range,
						key
					);

					result.forked |= subnotes.forked;
					result.types.insert(subnotes.types.begin(), subnotes.types.end());
				} break;

				case 0x5:	// A resource fork, GS/OS style.
					result.forked = true;
				break;

				case 0x1:
				case 0x2:
				case 0x3:
						// Various kinds of file; there is a differnece in how to get their
						// contents, but it doesn't matter here.
					result.types.insert(entry[0x10]);
				break;
			}
		}
	}

	return result;
}


bool is_iigs(const Storage::MassStorage::MassStorageDevice &device) {
	const auto volume = prodos_volume(device);
	if(!volume) {
		// Somewhat arbitrary, but default to the more-capable machine if there's not obviously
		// a valid volume at all.
		return true;
	}

	const auto file_notes = scan_files(device, *volume);
	if(file_notes.forked) {
		return true;
	}

	const std::set<uint8_t> iigs_file_types = {
		0x50,	// Apple IIgs word processor
		0x51,	// Apple IIgs spreadsheet
		0x52,	// Apple IIgs database
		0xab,	// Apple IIgs BASIC program
		0xac,	// Apple IIgs BASIC TDF
		0xad,	// Apple IIgs BASIC data
		0xb0,	// Apple IIgs source code
		0xb1,	// Apple IIgs object code
		0xb2,	// Apple IIgs library file
		0xb3,	// GS/OS application
		0xb4,	// GS/OS run-time library
		0xb5,	// GS/OS shell application
		0xbb,	// Apple IIgs device driver
		0xbd,	// GS/OS file system translator
		0xbf,	// GS/OS document
		0xc0,	// Packed super hi-res picture
		0xc1,	// Super hi-res picture
		0xf9,	// GS/OS system file
	};

	auto it1 = file_notes.types.begin();
	auto it2 = iigs_file_types.begin();

	while(it1 != file_notes.types.end() && it2 != iigs_file_types.end()) {
		if(*it1 == *it2) {
			return true;
		}
		if(*it1 < *it2) {
			++it1;
		} else {
			++it2;
		}
	}
	return false;
}

}

Analyser::Static::TargetList Analyser::Static::AppleIIMassStorage::GetTargets(
	const Media &media,
	const std::filesystem::path &,
	TargetPlatform::IntType,
	bool
) {
	if(media.mass_storage_devices.empty()) {
		return {};
	}
	const auto &device = media.mass_storage_devices[0];

	TargetList targets;
	if(is_iigs(*device)) {
		auto target = std::make_unique<AppleIIgs::Target>();
		target->media = media;
		target->scsi_controller = AppleIIgs::SCSIController::AppleSCSI;
		targets.push_back(std::move(target));
	} else {
		auto target = std::make_unique<AppleII::Target>();
		target->media = media;
		target->model = AppleII::Target::Model::EnhancedIIe;
		target->scsi_controller = AppleII::SCSIController::AppleSCSI;
		targets.push_back(std::move(target));
	}

	return targets;
}
