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
	const float samples_per_line,
	const float visible_samples
) : samples_per_line_(samples_per_line), visible_samples_(visible_samples) {}

FilterPair BandwidthLimitingFilterGenerator::filter() const {
	FilterPair result{};

	result.chroma =
		SignalProcessing::KaiserBessel::filter<SignalProcessing::ScalarType::Float>(
			Filter::MaxKernelSize,
			samples_per_line_,
			0.0f,
			visible_samples_ * 0.5f
		);

	result.luma =
		SignalProcessing::KaiserBessel::filter<SignalProcessing::ScalarType::Float>(
			Filter::MaxKernelSize,
			samples_per_line_,
			0.0f,
			visible_samples_
		);

	return result;
}

float BandwidthLimitingFilterGenerator::suggested_sample_multiplier(
	float cycles_per_line,
	const ScanTarget::Modals::DirectResolutionLimit &limit
) {
	const float per_line_adjustment =
		limit.cycles_to_pixels_multiplier / std::floor(limit.cycles_to_pixels_multiplier);
	const float numerator = 4.0f * limit.limit;
	const auto denominator = cycles_per_line;
	return std::floor((numerator + denominator - 1) / denominator) * per_line_adjustment;
}
