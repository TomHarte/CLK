//
//  Target.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 20/10/2020.
//  Copyright 2018 Thomas Harte. All rights reserved.
//

#pragma once

#include "Analyser/Static/StaticAnalyser.hpp"
#include "Reflection/Enum.hpp"
#include "Reflection/Struct.hpp"

#include "Analyser/Static/AppleII/Target.hpp"

namespace Analyser::Static::AppleIIgs {

using SCSIController = Analyser::Static::AppleII::SCSIController;

struct Target: public Analyser::Static::Target, public Reflection::StructImpl<Target> {
	ReflectableEnum(Model,
		ROM00,
		ROM01,
		ROM03
	);
	ReflectableEnum(MemoryModel,
		TwoHundredAndFiftySixKB,
		OneMB,
		EightMB
	);

	Model model = Model::ROM03;
	MemoryModel memory_model = MemoryModel::EightMB;
	SCSIController scsi_controller = SCSIController::None;

	Target() : Analyser::Static::Target(Machine::AppleIIgs) {}

private:
	friend Reflection::StructImpl<Target>;
	void declare_fields() {
		DeclareField(model);
		DeclareField(memory_model);
		DeclareField(scsi_controller);

		AnnounceEnum(Model);
		AnnounceEnum(MemoryModel);
		/* SCSIController is declared in its original namespace. */
	}
};

}
