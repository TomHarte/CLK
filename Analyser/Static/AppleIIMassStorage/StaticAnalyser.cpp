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

bool is_iigs(const Storage::MassStorage::MassStorageDevice &device) {
	const auto volume = prodos_volume(device);
	if(!volume) {
		// Somewhat arbitrary, but default to the more-capable machine if there's not obviously
		// a valid volume at all.
		return true;
	}

	// TODO: search ProDOS volume for target indicators.
	//
	// If there's a GS system, it's IIgs for sure. And it's probably worth installing
	// the SCSI drivers?
	//
	// If it's plain PRODOS then: ideas to come.
	return true;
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
