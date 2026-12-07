//
//  ProDOS.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 05/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

namespace Storage::MassStorage::Encodings::Apple::ProDOS {

struct FileType {
	static constexpr uint8_t Unknown							= 0x00;
	static constexpr uint8_t BadBlocks							= 0x01;
	static constexpr uint8_t PascalCode							= 0x02;
	static constexpr uint8_t PascalText							= 0x03;
	static constexpr uint8_t ASCIIText							= 0x04;
	static constexpr uint8_t PascalData							= 0x05;
	static constexpr uint8_t Binary								= 0x06;
	static constexpr uint8_t AppleIIIFont						= 0x07;
	static constexpr uint8_t AppleIIorIIIGraphics				= 0x08;
	static constexpr uint8_t AppleIIIBASICProgram				= 0x09;
	static constexpr uint8_t AppleIIIBASICData					= 0x0a;
	static constexpr uint8_t AppleIIorIIIWordProcessor			= 0x0b;
	static constexpr uint8_t AppleIIorIIISOSystemFile			= 0x0c;
	static constexpr uint8_t Folder								= 0x0f;

	static constexpr uint8_t AppleIIIRPSData					= 0x10;
	static constexpr uint8_t AppleIIIRPSIndex					= 0x11;
	static constexpr uint8_t AppleIIIAppleFileDiscard			= 0x12;
	static constexpr uint8_t AppleIIIAppleFileModel				= 0x13;
	static constexpr uint8_t AppleIIIAppleFileReportFormat		= 0x14;
	static constexpr uint8_t AppleIIIScreenLibrary				= 0x15;
	static constexpr uint8_t PFSDocument						= 0x16;
	static constexpr uint8_t AppleWorksDatabase					= 0x19;
	static constexpr uint8_t AppleWorksWordProcessor			= 0x1a;
	static constexpr uint8_t AppleWorksSpreadsheet				= 0x1b;

	static constexpr uint8_t DesktopManagerDocument				= 0x20;
	static constexpr uint8_t InstantPascalSource				= 0x21;
	static constexpr uint8_t USCDPascalVolume					= 0x22;
	static constexpr uint8_t AppleIIISOSDictionary				= 0x29;
	static constexpr uint8_t AppleIISourceCode					= 0x2a;
	static constexpr uint8_t AppleIIObjectCode					= 0x2b;
	static constexpr uint8_t AppleIIInterpretedCode				= 0x2c;
	static constexpr uint8_t AppleIILanguageData				= 0x2d;
	static constexpr uint8_t ProDOS8CodeModule					= 0x2e;

	static constexpr uint8_t DictionaryFile						= 0x40;
	static constexpr uint8_t OCRData							= 0x41;
	static constexpr uint8_t FileTypeNames						= 0x42;
	static constexpr uint8_t PeripheralData						= 0x43;

	static constexpr uint8_t AppleIIgsWordProcessor				= 0x50;
	static constexpr uint8_t AppleIIgsSpreadsheet				= 0x51;
	static constexpr uint8_t AppleIIgsDatabase					= 0x52;
	static constexpr uint8_t Drawing							= 0x53;
	static constexpr uint8_t DesktopPublishing					= 0x54;
	static constexpr uint8_t Hypermedia							= 0x55;
	static constexpr uint8_t EducationalData					= 0x56;
	static constexpr uint8_t Stationery							= 0x57;
	static constexpr uint8_t HelpFile							= 0x58;
	static constexpr uint8_t CommunicationsFile					= 0x59;
	static constexpr uint8_t ConfigurationFile					= 0x5a;
	static constexpr uint8_t AnimationFile						= 0x5b;
	static constexpr uint8_t MultimediaDocument					= 0x5c;
	static constexpr uint8_t GameOrEntertainmentDocument		= 0x5d;
	static constexpr uint8_t DevelopmentUtilityDocument			= 0x5e;
	static constexpr uint8_t FinancialDocument					= 0x5f;

	static constexpr uint8_t PCTransporterBIOS					= 0x6b;
	static constexpr uint8_t PCTransporterDriver				= 0x6d;
	static constexpr uint8_t PCTransporterPreboot				= 0x6e;
	static constexpr uint8_t PCTransporterVolume				= 0x6f;

	static constexpr uint8_t WordPerfectDocument				= 0xa0;
	static constexpr uint8_t AppleIIgsBASICProgram				= 0xab;
	static constexpr uint8_t AppleIIgsBASICTDF					= 0xac;
	static constexpr uint8_t AppleIIgsBASICData					= 0xad;

	static constexpr uint8_t AppleIIgsSourceCode				= 0xb0;
	static constexpr uint8_t AppleIIgsObjectCode				= 0xb1;
	static constexpr uint8_t AppleIIgsLibraryFile				= 0xb2;
	static constexpr uint8_t GSOSApplication					= 0xb3;
	static constexpr uint8_t GSOSRuntimeLibrary					= 0xb4;
	static constexpr uint8_t GSOSShellLibrary					= 0xb5;
	static constexpr uint8_t PermanentInitialisationFile		= 0xb6;
	static constexpr uint8_t TemporaryInitialisationFile		= 0xb7;
	static constexpr uint8_t NewDeskAccessory					= 0xb8;
	static constexpr uint8_t ClassicDeskAccessory				= 0xb9;
	static constexpr uint8_t Tool								= 0xba;
	static constexpr uint8_t AppleIIgsDeviceDriver				= 0xbb;
	static constexpr uint8_t LoadFileGeneric					= 0xbc;
	static constexpr uint8_t GSOSFileSystemTranslator			= 0xbd;
	static constexpr uint8_t GSOSDocument						= 0xbf;

	static constexpr uint8_t PackedSuperHiresPicture			= 0xc0;
	static constexpr uint8_t SuperHiresPicture					= 0xc1;
	static constexpr uint8_t PaintworksAnimation				= 0xc2;
	static constexpr uint8_t PaintworksPalette					= 0xc3;
	static constexpr uint8_t ObjectOrientedGraphics				= 0xc5;
	static constexpr uint8_t Script								= 0xc6;
	static constexpr uint8_t ControlPanelDocument				= 0xc7;
	static constexpr uint8_t Font								= 0xc8;
	static constexpr uint8_t FinderData							= 0xc9;
	static constexpr uint8_t Icons								= 0xca;

	static constexpr uint8_t MusicSequence						= 0xd5;
	static constexpr uint8_t Instrument							= 0xd6;
	static constexpr uint8_t MIDIData							= 0xd7;
	static constexpr uint8_t SampledSound						= 0xd8;
	static constexpr uint8_t DBMasterDocument					= 0xdb;
	static constexpr uint8_t DDDDeluxeArchive					= 0xdd;

	static constexpr uint8_t ArchivalLibrary					= 0xe0;
	static constexpr uint8_t AppleTalkData						= 0xe2;
	static constexpr uint8_t EDASM816RelocatableFile			= 0xe3;
	static constexpr uint8_t PascalArea							= 0xef;

	static constexpr uint8_t UserDefinedFile1					= 0xf1;
	static constexpr uint8_t UserDefinedFile2					= 0xf2;
	static constexpr uint8_t UserDefinedFile3					= 0xf3;
	static constexpr uint8_t UserDefinedFile4					= 0xf4;
	static constexpr uint8_t UserDefinedFile5					= 0xf5;
	static constexpr uint8_t UserDefinedFile6					= 0xf6;
	static constexpr uint8_t UserDefinedFile7					= 0xf7;
	static constexpr uint8_t UserDefinedFile8					= 0xf8;
	static constexpr uint8_t GSOSSystemFile						= 0xf9;
	static constexpr uint8_t IntegerBASICProgram				= 0xfa;
	static constexpr uint8_t IntegerBASICVariables				= 0xfb;
	static constexpr uint8_t ApplesoftBASICProgram				= 0xfc;
	static constexpr uint8_t ApplesoftBASICVariables			= 0xfd;
	static constexpr uint8_t RelocatableCode					= 0xfe;
	static constexpr uint8_t ProDOS8SystemProgram				= 0xff;
};

}
