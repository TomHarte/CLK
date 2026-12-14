//
//  Filter.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 12/12/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#pragma once

#include "SignalProcessing/FIRFilter.hpp"

#include <algorithm>

namespace Outputs::Display {

namespace Filter {
	/// Used by the other filter generators to determine recommendations as below.
	static constexpr float MinColourSubcarrierMultiplier = 8.0f;

	/// The largest size of filter this generator might produce.
	static constexpr size_t MaxKernelSize = 31;

	/// A suggested size, in pixels, for a buffer large enough to contain at least an entire line of composite or s-video samples, in PAL or NTSC,
	/// at a suitable precision for the filters this generator will produce to work acceptably.
	static constexpr int SuggestedBufferWidth = (MinColourSubcarrierMultiplier > 5.0f) ? 3072 : 1536;
}

struct FilterPair {
	SignalProcessing::FIRFilter<SignalProcessing::ScalarType::Float> luma;
	SignalProcessing::FIRFilter<SignalProcessing::ScalarType::Float> chroma;

	size_t size() const {
		return std::max(luma.size(), chroma.size());
	}
};

}
