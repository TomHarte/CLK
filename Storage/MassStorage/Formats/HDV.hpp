//
//  HDV.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 14/11/2022.
//  Copyright © 2022 Thomas Harte. All rights reserved.
//

#pragma once

#include "Storage/MassStorage/MassStorageDevice.hpp"
#include "Storage/FileHolder.hpp"
#include "Storage/MassStorage/Encodings/AppleIIVolume.hpp"

#include <filesystem>
#include <limits>
#include <optional>
#include <vector>

namespace Storage::MassStorage {

/*!
	Provides a @c MassStorageDevice containing an HDV image, which is a sector dump of
	the ProDOS volume of an Apple II drive.
*/
class HDV: public MassStorageDevice {
public:
	/*!
		Constructs an HDV with the contents of the file at the supplied path within
		the range given.

		Raises an exception if the file doesn't appear to be a valid Apple II mass storage image.
	*/
	HDV(const std::filesystem::path &, std::optional<long> start = {}, std::optional<long> size = {});

private:
	mutable FileHolder file_;
	long file_start_, image_size_;
	Storage::MassStorage::Encodings::AppleII::Mapper mapper_;

	/// @returns -1 if @c address is out of range; the offset into the file at which
	/// the block for @c address resides otherwise.
	long offset_for_block(ssize_t address) const;

	/* MassStorageDevices overrides. */
	size_t get_block_size() const final;
	size_t get_number_of_blocks() const final;
	std::vector<uint8_t> get_block(size_t) const final;
	void set_block(size_t, std::span<const uint8_t>) final;
};

}
