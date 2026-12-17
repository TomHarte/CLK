//
//  OricMFMDSK.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 21/11/2016.
//  Copyright 2016 Thomas Harte. All rights reserved.
//

#include "OricMFMDSK.hpp"

#include "Storage/Disk/Encodings/MFM/Constants.hpp"
#include "Storage/Disk/Encodings/MFM/Shifter.hpp"
#include "Storage/Disk/Encodings/MFM/Encoder.hpp"
#include "Storage/Disk/Track/PCMTrack.hpp"
#include "Storage/Disk/Track/TrackSerialiser.hpp"

using namespace Storage::Disk;

OricMFMDSK::OricMFMDSK(const std::filesystem::path &path) :
		file_(path) {
	if(!file_.check_signature<SignatureType::String>("MFM_DISK"))
		throw Error::InvalidFormat;

	using Storage::FileUtils::LittleEndian::get;
	head_count_ = get<uint32_t>(file_);
	track_count_ = get<uint32_t>(file_);
	geometry_type_ = get<uint32_t>(file_);

	if(geometry_type_ < 1 || geometry_type_ > 2)
		throw Error::InvalidFormat;
}

HeadPosition OricMFMDSK::maximum_head_position() const {
	return HeadPosition(int(track_count_));
}

int OricMFMDSK::head_count() const {
	return int(head_count_);
}

long OricMFMDSK::get_file_offset_for_position(Track::Address address) const {
	int seek_offset = 0;
	switch(geometry_type_) {
		case 1:
			seek_offset = address.head * int(track_count_) + address.position.as_int();
		break;
		case 2:
			seek_offset = address.position.as_int() * int(track_count_ * head_count_) + address.head;
		break;
	}
	return long(seek_offset) * 6400 + 256;
}

std::unique_ptr<Track> OricMFMDSK::track_at_position(const Track::Address address) const {
	PCMSegment segment;
	{
		std::lock_guard lock_guard(file_.file_access_mutex());
		file_.seek(get_file_offset_for_position(address), Whence::SET);

		// The file format omits clock bits. So it's not a genuine MFM capture.
		// A consumer must contextually guess when an FB, FC, etc is meant to be a control mark.
		std::size_t track_offset = 0;
		uint8_t last_header[6] = {0, 0, 0, 0, 0, 0};
		std::unique_ptr<Encodings::MFM::Encoder> encoder = Encodings::MFM::GetMFMEncoder(segment.data);
		bool did_sync = false;
		while(track_offset < 6250) {
			uint8_t next_byte = file_.get();
			track_offset++;

			switch(next_byte) {
				default: {
					encoder->add_byte(next_byte);
					if(did_sync) {
						switch(next_byte) {
							default: break;

							case 0xfe:
								for(int byte = 0; byte < 6; byte++) {
									last_header[byte] = file_.get();
									encoder->add_byte(last_header[byte]);
									++track_offset;
									if(track_offset == 6250) break;
								}
							break;

							case 0xfb:
								for(int byte = 0; byte < (128 << last_header[3]) + 2; byte++) {
									encoder->add_byte(file_.get());
									++track_offset;
									// Special exception: don't interrupt a sector body if it seems to
									// be about to run over the end of the track. It seems like BD-500
									// disks break the usual 6250-byte rule, pushing out to just less
									// than 6400 bytes total.
									if(track_offset == 6400) break;
								}
							break;
						}
					}

					did_sync = false;
				}
				break;

				case 0xa1:	// a synchronisation mark that implies a sector or header coming
					encoder->output_short(Storage::Encodings::MFM::MFMSync);
					did_sync = true;
				break;

				case 0xc2:	// an 'ordinary' synchronisation mark
					encoder->output_short(Storage::Encodings::MFM::MFMIndexSync);
				break;
			}
		}
	}

	return std::make_unique<PCMTrack>(segment);
}

void OricMFMDSK::set_tracks(const std::map<Track::Address, std::unique_ptr<Track>> &tracks) {
	for(const auto &track : tracks) {
		PCMSegment segment = Storage::Disk::track_serialisation(*track.second, Storage::Encodings::MFM::MFMBitLength);
		Storage::Encodings::MFM::Shifter shifter;
		shifter.set_is_mfm(true);
		shifter.set_should_obey_syncs(true);
		std::vector<uint8_t> parsed_track;
		int size = 0;
		int offset = 0;
		bool capture_size = false;
		uint8_t sync_history = 0;

		for(const auto bit : segment.data) {
			shifter.add_input_bit(bit ? 1 : 0);
			if(shifter.get_token() == Storage::Encodings::MFM::Shifter::Token::None) continue;

			//
			// Notes on the sync insertion process below:
			//
			// Byte values in this file format can be converted to real disk contents only with a decent amount of
			// implicit context — e.g. A1 is the sync mark if you're not within the body of a sector but it's just the
			// regular value A1 if you are.
			//
			// However there are no authoritative specification as to the rules on drawing implications.
			//
			// Some tools will recognise A1 as sync only if it appears three times in succession, as per the idiomatic
			// initial formatting of a disk. This emulator, however, will possibly get only two of them from .get_byte()
			// below if it was out of synchronisation when the first was discovered (especially where the on-disk bit
			// rate is sufficiently far from the writing bit rate).
			//
			// The special trap below therefore looks for anywhere that exactly two sync marks were seen with non-syncs
			// on either side. In that case it silently throws in a third.
			//
			// Again, to emphasise: this isn't necessarily accurate to the flux, and I don't believe three sync marks
			// to be necessary for a disk controller. It's more to do with maintaining the idiomatic contents of the
			// loosely-defined file format.
			//

			// Retain a short history of recently-encountered tokens, classified as either sync
			// or not sync.
			sync_history <<= 1;
			if(shifter.get_token() == Storage::Encodings::MFM::Shifter::Token::Sync) {
				sync_history |= 1;
			}

			// If only two sync were observed in succession, force a third.
			if((sync_history & 0b1111) == 0b0110) {
				parsed_track.push_back(0xa1);
			}

			//
			// End sync insertion.
			//

			parsed_track.push_back(shifter.get_byte());

			if(offset) {
				offset--;
				if(!offset) {
					shifter.set_should_obey_syncs(true);
				}
				if(capture_size && offset == 2) {
					size = parsed_track.back();
					capture_size = false;
				}
			}

			if(	shifter.get_token() == Storage::Encodings::MFM::Shifter::Token::Data ||
				shifter.get_token() == Storage::Encodings::MFM::Shifter::Token::DeletedData) {
				offset = 128 << size;
				shifter.set_should_obey_syncs(false);
			}

			if(shifter.get_token() == Storage::Encodings::MFM::Shifter::Token::ID) {
				offset = 6;
				shifter.set_should_obey_syncs(false);
				capture_size = true;
			}
		}

		long file_offset = get_file_offset_for_position(track.first);

		std::lock_guard lock_guard(file_.file_access_mutex());
		file_.seek(file_offset, Whence::SET);
		std::size_t track_size = std::min(size_t(6400), parsed_track.size());
		file_.write(parsed_track.data(), track_size);
	}
}

bool OricMFMDSK::is_read_only() const {
	return file_.is_known_read_only();
}

bool OricMFMDSK::represents(const std::filesystem::path &path) const {
	return path == file_.path();
}
