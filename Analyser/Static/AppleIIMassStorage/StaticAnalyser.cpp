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

Analyser::Static::TargetList Analyser::Static::AppleIIMassStorage::GetTargets(
	const Media &media,
	const std::filesystem::path &,
	TargetPlatform::IntType,
	bool
) {
	// TODO: make intelligent selection.
	const bool is_iigs = true;

	TargetList targets;
	if(is_iigs) {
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
