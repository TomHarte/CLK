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

// TODO: one day, maybe, add the Apple III?

#include "Storage/MassStorage/Encodings/ProDOS.hpp"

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


std::optional<bool> is_iigs(const Storage::MassStorage::MassStorageDevice &device) {
	const auto volume = prodos_volume(device);
	if(!volume) {
		// No ProDOS volume found => not an Apple II image, for practical purposes.
		return std::nullopt;
	}

	const auto file_notes = scan_files(device, *volume);
	if(file_notes.forked) {
		return true;
	}

	using namespace Storage::MassStorage::Encodings::Apple::ProDOS;

	// Likely non-exhaustive, these are the filetypes that very obviously
	// indicate an Apple IIgs is expected by having Apple IIgs or GS/OS
	// in the name..
	const std::set<uint8_t> iigs_file_types = {
		FileType::AppleIIgsWordProcessor,
		FileType::AppleIIgsSpreadsheet,
		FileType::AppleIIgsDatabase,
		FileType::AppleIIgsBASICProgram,
		FileType::AppleIIgsBASICTDF,
		FileType::AppleIIgsBASICData,
		FileType::AppleIIgsSourceCode,
		FileType::AppleIIgsObjectCode,
		FileType::AppleIIgsLibraryFile,
		FileType::GSOSApplication,
		FileType::GSOSRuntimeLibrary,
		FileType::GSOSShellLibrary,
		FileType::AppleIIgsDeviceDriver,
		FileType::GSOSFileSystemTranslator,
		FileType::GSOSDocument,
		FileType::PackedSuperHiresPicture,
		FileType::SuperHiresPicture,
		FileType::GSOSSystemFile,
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

	const auto is_iigs = ::is_iigs(*device);
	if(!is_iigs.has_value()) {
		return {};
	}

	TargetList targets;
	if(*is_iigs) {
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
