//
//  BandwidthLimitingFilterGenerator.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 12/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "Filter.hpp"

#include "Outputs/ScanTarget.hpp"

namespace Outputs::Display {

struct BandwidthLimitingFilterGenerator {
	BandwidthLimitingFilterGenerator(
		float samples_per_line,
		float visible_samples
	);

	/// Provides a suggested multiplier for an RGB or monochrome composite source with a resolution limit.
	static float suggested_sample_multiplier(
		float cycles_per_line,
		const ScanTarget::Modals::DirectResolutionLimit &
	);

	FilterPair filter() const;

private:
	float samples_per_line_;
	float visible_samples_;
};

}
