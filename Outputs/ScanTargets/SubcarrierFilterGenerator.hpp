//
//  FilterGenerator.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 11/01/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "Filter.hpp"

#include "Outputs/ScanTarget.hpp"

namespace Outputs::Display {

struct SubcarrierFilterGenerator {
	/// Provides a suggested multiplier to map from input locations measured in terms of `samples_per_line` to locations within a buffer that is
	/// at most `buffer_width` in size in order to capture sufficient detail to do a good job of decoding composite video with a subcarrier
	/// at `per_line_subcarrier_frequency`.
	static float suggested_sample_multiplier(
		InputDataType,
		float per_line_subcarrier_frequency,
		int samples_per_line,
		int buffer_width = Filter::SuggestedBufferWidth
	);

	enum class DecodingPath {
		Composite,
		SVideo
	};

	SubcarrierFilterGenerator(
		float samples_per_line,
		float subcarrier_frequency,
		DecodingPath
	);

	/// A pair of filters to separate luminance and chrominance from an input of composite scalars.
	/// Chrominance returned remains QAM encoded.
	FilterPair separation_filter() const;

	/// Pairs a post-demodulation filter to apply to the chrominance channels after the trigonmetric part of
	/// QAM demodulation, to either a passthrough or a sharpen on luminance.
	FilterPair demodulation_filter() const;

private:
	float samples_per_line_;
	float subcarrier_frequency_;
	DecodingPath decoding_path_;

	float radians_per_sample() const;
};

}
