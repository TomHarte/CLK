//
//  TargetPlatforms.h
//  Clock Signal
//
//  Created by Thomas Harte on 27/08/2017.
//  Copyright 2017 Thomas Harte. All rights reserved.
//

#pragma once

#include <cstdint>

namespace TargetPlatform {

using IntType = uint32_t;

constexpr IntType bit(const int index) {
	return 1 << index;
}

// The below is somehwat overspecified because some of the file formats already supported by this
// emulator can self-specify platforms beyond those the emulator otherwise implements.
enum Type: IntType {
	AcornAtom			=	bit(0),
	AcornElectron		=	bit(1),
	Amiga				=	bit(2),
	AmstradCPC			=	bit(3),
	AppleII				=	bit(4),
	AppleIIgs			=	bit(5),
	AppleIIMassStorage	=	AppleIIgs, //bit(6),		// i.e. a mass-storage device for the II or GS
	Archimedes			=	bit(7),
	Atari2600			=	bit(8),
	AtariST				=	bit(9),
	BBCMaster			=	bit(10),
	BBCModelA			=	bit(11),
	BBCModelB			=	bit(12),
	C64					=	bit(13),
	Coleco				=	bit(14),
	DiskII				=	bit(15),
	Enterprise			=	bit(16),
	FAT12				=	bit(17),
	Macintosh			=	bit(18),
	MSX					=	bit(19),
	Oric				=	bit(20),
	PCCompatible		=	bit(21),
	Plus4				=	bit(22),
	Sega				=	bit(23),
	TandyCoCo			=	bit(24),
	ThomsonMO			=	bit(25),
	ThomsonTO			=	bit(26),
	Vic20				=	bit(27),
	ZX80				=	bit(28),
	ZX81				=	bit(29),
	ZXSpectrum			=	bit(30),

	Acorn				=	AcornAtom | AcornElectron | BBCMaster | BBCModelA | BBCModelB | Archimedes,
	Commodore8bit		=	C64 | Plus4 | Vic20,
	Commodore			=	Amiga | Commodore8bit,
	ZX8081				=	ZX80 | ZX81,

	AllCartridge		=	Atari2600 | AcornElectron | Coleco | MSX,
	AllDisk				=
		Acorn | Commodore | AmstradCPC | C64 | Oric | MSX | ZXSpectrum |
		Macintosh | AtariST | DiskII | PCCompatible | FAT12,
	AllTape				=
		Acorn | AmstradCPC | Commodore8bit | Oric | ZX8081 | MSX | ZXSpectrum |
		ThomsonMO | ThomsonTO,

	All					=	~IntType(0),
};

class Distinguisher {
public:
	virtual Type target_platforms() = 0;
};

class Recipient {
public:
	virtual void set_target_platforms(Type) = 0;
};

}
