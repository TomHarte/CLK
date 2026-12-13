//
//  CopiesAndFills.metal
//  Clock Signal
//
//  Created by Thomas Harte on 06/01/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#include "interpolators.hpp"
#include "uniforms.hpp"

#include <metal_stdlib>

namespace {
constexpr metal::sampler nearestSampler(
	metal::coord::pixel,
	metal::address::clamp_to_edge,
	metal::filter::nearest
);

constexpr metal::sampler linearSampler(
	metal::coord::pixel,
	metal::address::clamp_to_edge,
	metal::filter::linear
);
}

/// Point-samples @c texture to copy directly from source to target.
fragment half4 copyFragment(
	const CopyInterpolator vert [[stage_in]],
	const metal::texture2d<half> texture [[texture(0)]]
) {
	return texture.sample(nearestSampler, vert.textureCoordinates);
}

/// Bilinearly samples @c texture.
fragment half4 interpolateCopyFragment(
	const CopyInterpolator vert [[stage_in]],
	const metal::texture2d<half> texture [[texture(0)]]
) {
	return texture.sample(linearSampler, vert.textureCoordinates);
}

fragment half4 interpolateCopyFragmentToRGB(
	const CopyInterpolator vert [[stage_in]],
	const constant Uniforms &uniforms [[buffer(0)]],
	const metal::texture2d<half> texture [[texture(0)]]
) {
	const auto source = texture.sample(linearSampler, vert.textureCoordinates);
	return half4(uniforms.toRGB * source.rgb, source.a);
}

fragment half4 equalMixFragment(
	const CopyInterpolator vert [[stage_in]],
	const metal::texture2d<half> texture1 [[texture(0)]],
	const metal::texture2d<half> texture2 [[texture(1)]]
) {
	return
		metal::mix(
			texture1.sample(nearestSampler, vert.textureCoordinates),
			texture2.sample(nearestSampler, vert.textureCoordinates),
			0.5
		);
}

fragment half4 interpolateEqualMixFragment(
	const CopyInterpolator vert [[stage_in]],
	const metal::texture2d<half> texture1 [[texture(0)]],
	const metal::texture2d<half> texture2 [[texture(1)]]
) {
	return
		metal::mix(
			texture1.sample(linearSampler, vert.textureCoordinates),
			texture2.sample(linearSampler, vert.textureCoordinates),
			0.5
		);
}

fragment half4 weightedMixFragment(
	const CopyInterpolator vert [[stage_in]],
	const constant Uniforms &uniforms [[buffer(0)]],
	const metal::texture2d<half> texture1 [[texture(0)]],
	const metal::texture2d<half> texture2 [[texture(1)]]
) {
	return
		metal::mix(
			texture1.sample(nearestSampler, vert.textureCoordinates),
			texture2.sample(nearestSampler, vert.textureCoordinates),
			uniforms.weightedMixAlpha
		);
}

fragment half4 interpolateWeightedMixFragment(
	const CopyInterpolator vert [[stage_in]],
	const constant Uniforms &uniforms [[buffer(0)]],
	const metal::texture2d<half> texture1 [[texture(0)]],
	const metal::texture2d<half> texture2 [[texture(1)]]
) {
	return
		metal::mix(
			texture1.sample(linearSampler, vert.textureCoordinates),
			texture2.sample(linearSampler, vert.textureCoordinates),
			uniforms.weightedMixAlpha
		);
}

/// Fills with black.
fragment half4 clearFragment(
	const constant Uniforms &uniforms [[buffer(0)]]
) {
	return half4(0.0, 0.0, 0.0, uniforms.outputAlpha);
}
