//
//  BandwidthLimitingFilterGenerator.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 12/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "Filter.hpp"

namespace Outputs::Display {

struct BandwidthLimitingFilterGenerator {
	BandwidthLimitingFilterGenerator(
		float samples_per_line,
		float visible_samples
	);

	FilterPair filter() const;

private:
	float samples_per_line_;
	float visible_samples_;
};

}
