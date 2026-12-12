//
//  BandwidthLimitingFilterGenerator.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 12/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#include "BandwidthLimitingFilterGenerator.hpp"

using namespace Outputs::Display;

BandwidthLimitingFilterGenerator::BandwidthLimitingFilterGenerator(
	float samples_per_line,
	float visible_samples
) : samples_per_line_(samples_per_line), visible_samples_(visible_samples) {}

FilterPair BandwidthLimitingFilterGenerator::filter() const {
	FilterPair result{};

	result.chroma =
		SignalProcessing::Box::filter<SignalProcessing::ScalarType::Float>(
			1.0f,
			1.0f
		);
//		SignalProcessing::KaiserBessel::filter<SignalProcessing::ScalarType::Float>(
//			Filter::MaxKernelSize,
//			samples_per_line_,
//			0.0f,
//			visible_samples_ * 0.25f
//		);

	result.luma = result.chroma;
//		SignalProcessing::KaiserBessel::filter<SignalProcessing::ScalarType::Float>(
//			Filter::MaxKernelSize,
//			samples_per_line_,
//			0.0f,
//			visible_samples_
//		);

	return result;
}
