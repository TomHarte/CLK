//
//  CompositionShader.cpp
//  Clock Signal Kiosk
//
//  Created by Thomas Harte on 26/01/2026.
//  Copyright © 2026 Thomas Harte. All rights reserved.
//

#include "CompositionShader.hpp"

#include "CommonAtrributes.hpp"
#include "Outputs/ScanTargets/BufferingScanTarget.hpp"

namespace {

// To compile the below shader programs:
//
//	(1)	#define output type; one of:
//			OUTPUT_COMPOSITE
//			OUTPUT_SVIDEO
//			OUTPUT_RGB
//			OUTPUT_INTERNAL_COLOUR_SPACE
//	(2)	#define the input format; one of:
//			INPUT_LUMINANCE1
//			INPUT_LUMINANCE8
//			INPUT_PHASE_LINKED_LUMINANCE8
//			INPUT_LUMINANCE8_PHASE8
//			INPUT_RED1_GREEN1_BLUE1
//			INPUT_RED2_GREEN2_BLUE2
//			INPUT_RED4_GREEN4_BLUE4
//			INPUT_RED8_GREEN8_BLUE8

constexpr char scan_output_vertex_shader[] = R"glsl(

uniform vec2 positionScale;
uniform vec2 sourceSize;
uniform float lineHeight;
uniform mat3 scale;
uniform float unitPhaseOffset;

in vec2 scanEndpoint0Position;
in float scanEndpoint0DataOffset;
in float scanEndpoint0CompositeAngle;

in vec2 scanEndpoint1Position;
in float scanEndpoint1DataOffset;
in float scanEndpoint1CompositeAngle;

in float scanDataY;
in float scanCompositeAmplitude;

out vec2 coordinate;
out float phase;
out float unitPhase;
out float compositeAmplitude;

void main(void) {
	float lateral = float(gl_VertexID & 1);
	float longitudinal = float((gl_VertexID & 2) >> 1);

	// Phase and amplitude.
	unitPhase = mix(
		scanEndpoint0CompositeAngle,
		scanEndpoint1CompositeAngle,
		lateral
	) / 64.0;
	phase = 2.0 * 3.141592654 * unitPhase;
	compositeAmplitude = scanCompositeAmplitude;
	unitPhase -= sign(unitPhase) * unitPhaseOffset;

	coordinate = vec2(
		mix(
			scanEndpoint0DataOffset,
			scanEndpoint1DataOffset,
			lateral
		),
		scanDataY + 0.5
	) / sourceSize;

	vec2 tangent = normalize(scanEndpoint1Position - scanEndpoint0Position);
	vec2 normal = vec2(tangent.y, -tangent.x);

	vec2 centre =
		mix(
			scanEndpoint0Position,
			scanEndpoint1Position,
			lateral
		) / positionScale;
	gl_Position =
		vec4(
			(scale * vec3(centre + (longitudinal - 0.5) * normal * lineHeight, 1.0)).xy,
			0.0,
			1.0
		);
}
)glsl";

constexpr char composition_vertex_shader[] = R"glsl(

uniform float cyclesSinceRetraceMultiplier;
uniform vec2 sourceSize;
uniform vec2 targetSize;
uniform float unitPhaseOffset;

in float scanEndpoint0CyclesSinceRetrace;
in float scanEndpoint0DataOffset;
in float scanEndpoint0CompositeAngle;

in float scanEndpoint1CyclesSinceRetrace;
in float scanEndpoint1DataOffset;
in float scanEndpoint1CompositeAngle;

in float scanDataY;
in float scanLine;
in float scanCompositeAmplitude;

out vec2 coordinate;
out float phase;
out float unitPhase;
out float compositeAmplitude;

void main(void) {
	float lateral = float(gl_VertexID & 1);
	float longitudinal = float((gl_VertexID & 2) >> 1);

	// Texture: interpolates x = [start -> end]DataX; y = dataY.
	coordinate = vec2(
		mix(
			scanEndpoint0DataOffset,
			scanEndpoint1DataOffset,
			lateral
		),
		scanDataY + 0.5
	) / sourceSize;

	// Phase and amplitude.
	unitPhase = mix(
		scanEndpoint0CompositeAngle,
		scanEndpoint1CompositeAngle,
		lateral
	) / 64.0;
	phase = 2.0 * 3.141592654 * unitPhase;
	compositeAmplitude = scanCompositeAmplitude;
	unitPhase -= sign(unitPhase) * unitPhaseOffset;

	// Position: inteprolates x = [start -> end]Clock; y = line.
	vec2 eyePosition = vec2(
		mix(
			scanEndpoint0CyclesSinceRetrace,
			scanEndpoint1CyclesSinceRetrace,
			lateral
		) * cyclesSinceRetraceMultiplier,
		scanLine + longitudinal
	) / targetSize;
	gl_Position = vec4(
		eyePosition * vec2(2.0, -2.0) + vec2(-1.0, 1.0),
		0.0,
		1.0
	);
}

)glsl";

constexpr char fragment_shader[] = R"glsl(

uniform mat3 fromRGB;
uniform usampler2D source;

in vec2 coordinate;
in float phase;
in float unitPhase;
in float compositeAmplitude;

vec2 quadrature() {
	return vec2(cos(phase), sin(phase));
}

vec2 boxed(vec2 val) {
	return val * vec2(0.5) + vec2(0.5);
}



#ifdef INPUT_LUMINANCE1

	vec4 sample_composite() {
		return vec4(
			clamp(float(texture(source, coordinate).r), 0.0, 1.0),
			boxed(quadrature()),
			compositeAmplitude
		);
	}

	vec3 sample_rgb() {
		return clamp(vec3(texture(source, coordinate).rrr), vec3(0.0), vec3(1.0));
	}

#endif



#ifdef INPUT_LUMINANCE8

	vec4 sample_composite() {
		return vec4(
			float(texture(source, coordinate).r) / 255.0,
			boxed(quadrature()),
			compositeAmplitude
		);
	}

	vec3 sample_rgb() {
		return vec3(texture(source, coordinate).rrr) / 255.0;
	}

#endif



#ifdef INPUT_PHASE_LINKED_LUMINANCE8

	vec4 sample_composite() {
		vec4 source = vec4(texture(source, coordinate)) / 255.0;
		int offset = int(floor(unitPhase * 4.0)) & 3;
		return vec4(
			source[offset],
			boxed(quadrature()),
			compositeAmplitude
		);
	}

#endif



#ifdef INPUT_LUMINANCE8_PHASE8

	#define SYNTHESISE_COMPOSITE
	#define SYNTHESISE_FROM_RAW_SVIDEO

	vec2 sample_svideo_raw() {
		vec2 source = vec2(texture(source, coordinate).rg) / 255.0;
		float phaseOffset = source.g * 3.141592654 * 4.0;
		float chroma = step(source.g, 0.75) * cos(phaseOffset + phase);

		return vec2(
			source.r,
			chroma
		);
	}

#endif



#ifdef INPUT_RED1_GREEN1_BLUE1

	#define SYNTHESISE_SVIDEO
	#define SYNTHESISE_COMPOSITE

	vec3 sample_rgb() {
		uvec3 colour = texture(source, coordinate).rrr & uvec3(4u, 2u, 1u);
		return clamp(vec3(colour), 0.0, 1.0);
	}

#endif



#ifdef INPUT_RED2_GREEN2_BLUE2

	#define SYNTHESISE_SVIDEO
	#define SYNTHESISE_COMPOSITE

	vec3 sample_rgb() {
		uint colour = texture(source, coordinate).r;
		return vec3(
			float((colour >> 4) & 3u),
			float((colour >> 2) & 3u),
			float((colour >> 0) & 3u)
		) / 3.0;
	}

#endif



#ifdef INPUT_RED4_GREEN4_BLUE4

	#define SYNTHESISE_SVIDEO
	#define SYNTHESISE_COMPOSITE

	vec3 sample_rgb() {
		uvec2 colour = texture(source, coordinate).rg;
		return vec3(
			float(colour.r) / 15.0,
			float(colour.g & 240u) / 240.0,
			float(colour.g & 15u) / 15.0
		);
	}

#endif



#ifdef INPUT_RED8_GREEN8_BLUE8

	#define SYNTHESISE_SVIDEO
	#define SYNTHESISE_COMPOSITE

	vec3 sample_rgb() {
		return vec3(texture(source, coordinate).rgb) / 255.0;
	}

#endif



#ifdef SYNTHESISE_COMPOSITE

	#ifdef SYNTHESISE_SVIDEO

		vec4 sample_composite() {
			vec3 colour = fromRGB * sample_rgb();
			vec2 q = quadrature();

			float chroma = dot(q, colour.gb);

			return vec4(
				colour.r * (1.0 - 2.0 * compositeAmplitude) + chroma * compositeAmplitude,
				boxed(q),
				compositeAmplitude
			);
		}

	#else

		vec4 sample_composite() {
			vec2 colour = sample_svideo_raw();

			return vec4(
				colour.r * (1.0 - 2.0 * compositeAmplitude) + colour.g * compositeAmplitude,
				boxed(quadrature()),
				compositeAmplitude
			);
		}

	#endif

#endif



#ifdef SYNTHESISE_SVIDEO

	vec4 sample_svideo() {
		vec3 colour = fromRGB * sample_rgb();
		vec2 q = quadrature();
		float chroma = dot(q, colour.gb);

		return vec4(
			colour.r,
			boxed(chroma * q),
			1.0
		);
	}

#endif



#ifdef SYNTHESISE_FROM_RAW_SVIDEO

	vec4 sample_svideo() {
		vec2 source = sample_svideo_raw();
		vec2 q = quadrature();

		return vec4(
			source.r,
			boxed(source.g * q),
			1.0
		);
	}

#endif



out vec4 outputColour;
uniform float alpha;

void main(void) {

#ifdef OUTPUT_COMPOSITE
	outputColour = sample_composite();
#endif

#ifdef OUTPUT_COMPOSITE_FINALISED
	outputColour = vec4(sample_composite().rrr, alpha);
#endif

#ifdef OUTPUT_SVIDEO
	outputColour = sample_svideo();
#endif

#ifdef OUTPUT_RGB
	outputColour = vec4(sample_rgb(), alpha);
#endif

#ifdef OUTPUT_INTERNAL_COLOUR_SPACE
	outputColour = vec4(fromRGB * sample_rgb() + vec3(0.0, 0.5, 0.5), alpha);
#endif

}

)glsl";

std::string prefix(const Outputs::Display::InputDataType input) {
	std::string prefix = "#define INPUT_";
	prefix += [&] {
		switch(input) {
			using enum Outputs::Display::InputDataType;

			case Luminance1: return "LUMINANCE1";
			case Luminance8: return "LUMINANCE8";
			case PhaseLinkedLuminance8: return "PHASE_LINKED_LUMINANCE8";
			case Luminance8Phase8: return "LUMINANCE8_PHASE8";
			case Red1Green1Blue1: return "RED1_GREEN1_BLUE1";
			case Red2Green2Blue2: return "RED2_GREEN2_BLUE2";
			case Red4Green4Blue4: return "RED4_GREEN4_BLUE4";
			case Red8Green8Blue8: return "RED8_GREEN8_BLUE8";
		}
		__builtin_unreachable();
	} ();
	prefix += "\n";
	return prefix;
}

std::string prefix(
	const Outputs::Display::DisplayType display,
	const bool for_bandwidth_limiter,
	const bool for_composition
) {
	std::string prefix = "#define OUTPUT_";
	prefix += [&] {
		switch(display) {
			using enum Outputs::Display::DisplayType;

			case RGB: return for_bandwidth_limiter ? "INTERNAL_COLOUR_SPACE" : "RGB";
			case SVideo: return "SVIDEO";
			case CompositeColour:
			case CompositeMonochrome:
				return for_composition ? "COMPOSITE" : "COMPOSITE_FINALISED";
		}
		__builtin_unreachable();
	} ();
	prefix += "\n";
	return prefix;
}

enum class AttributesType {
	ToLines,
	ToOutput
};

template <AttributesType type>
void enable_vertex_attributes(
	Outputs::Display::OpenGL::Shader &shader,
	const Outputs::Display::OpenGL::VertexArray &vertex_array
) {
	Outputs::Display::BufferingScanTarget::Scan scan;
	vertex_array.bind_all();
	const auto enable = [&](const std::string &name, auto &element, const bool normalise, const GLint size) {
		assert(sizeof(element) == 1 || sizeof(element) == 2);
		shader.enable_vertex_attribute_with_pointer(
			name,
			size,
			sizeof(element) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE,
			normalise ? GL_TRUE : GL_FALSE,
			sizeof(scan),
			reinterpret_cast<void *>((reinterpret_cast<uint8_t *>(&element) - reinterpret_cast<uint8_t *>(&scan))),
			1
		);
	};

	for(int c = 0; c < 2; c++) {
		const std::string endpoint = std::string("scanEndpoint") + std::to_string(c);

		enable(endpoint + "DataOffset", scan.scan.end_points[c].data_offset, false, 1);
		enable(endpoint + "CompositeAngle", scan.scan.end_points[c].composite_angle, false, 1);

		if constexpr (type == AttributesType::ToOutput) {
			enable(endpoint + "Position", scan.scan.end_points[c].x, false, 2);
		}
		if constexpr (type == AttributesType::ToLines) {
			enable(
				endpoint + "CyclesSinceRetrace",
				scan.scan.end_points[c].cycles_since_end_of_horizontal_retrace,
				false,
				1
			);
		}
	}

	enable("scanDataY", scan.data_y, false, 1);
	enable("scanCompositeAmplitude", scan.scan.composite_amplitude, true, 1);
	if(type == AttributesType::ToLines) {
		enable("scanLine", scan.line, false, 1);
	}
}

}

using namespace Outputs::Display;

OpenGL::Shader OpenGL::composition_shader(
	const OpenGL::API api,
	const InputDataType input,
	const DisplayType display,
	const ColourSpace colour_space,
	const float cycles_multiplier,
	const float phase_linked_luminance_offset,
	const bool has_bandwidth_limit,
	const int source_width,
	const int source_height,
	const int target_width,
	const int target_height,
	const VertexArray &vertex_array,
	const GLenum source_texture_unit
) {
	//
	// Compose and compiler shader.
	//
	std::string prefix = ::prefix(input) + ::prefix(display, has_bandwidth_limit, true);

	auto shader = OpenGL::Shader(
		api,
		prefix + composition_vertex_shader,
		prefix + fragment_shader,
		scan_attributes()
	);
	enable_vertex_attributes<AttributesType::ToLines>(shader, vertex_array);

	//
	// Set uniforms.
	//
	shader.set_uniform("cyclesSinceRetraceMultiplier", GLfloat(cycles_multiplier));
	shader.set_uniform("sourceSize", GLfloat(source_width), GLfloat(source_height));
	shader.set_uniform("targetSize", GLfloat(target_width), GLfloat(target_height));
	shader.set_uniform("source", GLint(source_texture_unit - GL_TEXTURE0));
	shader.set_uniform_matrix("fromRGB", 3, false, from_rgb_matrix(colour_space).data());
	shader.set_uniform("unitPhaseOffset",
		input == InputDataType::PhaseLinkedLuminance8 ?
			GLfloat(phase_linked_luminance_offset) : GLfloat(0.0f)
	);

	return shader;
}

OpenGL::ScanOutputShader::ScanOutputShader(
	const API api,
	const InputDataType input,
	const DisplayType display,
	const ColourSpace colour_space,
	const int expected_vertical_lines,
	const int scale_x,
	const int scale_y,
	const int source_width,
	const int source_height,
	const VertexArray &vertex_array,
	const GLenum source_texture_unit
) {
	shader_ = OpenGL::Shader(
		api,
		scan_output_vertex_shader,
		prefix(input) + prefix(display, false, false) + fragment_shader,
		scan_attributes()
	);
	enable_vertex_attributes<AttributesType::ToOutput>(shader_, vertex_array);

	shader_.set_uniform("sourceSize", GLfloat(source_width), GLfloat(source_height));
	shader_.set_uniform("lineHeight", 1.05f / GLfloat(expected_vertical_lines));
	shader_.set_uniform("positionScale", GLfloat(scale_x), GLfloat(scale_y));
	shader_.set_uniform("source", GLint(source_texture_unit - GL_TEXTURE0));
	shader_.set_uniform_matrix("fromRGB", 3, false, from_rgb_matrix(colour_space).data());

	// TODO: unitPhaseOffset properly.
	shader_.set_uniform("unitPhaseOffset", 0.0f);
}

void OpenGL::ScanOutputShader::set_aspect_ratio_transformation(const std::array<float, 9> &transform) {
	shader_.set_uniform_matrix("scale", 3, false, transform.data());
}

void OpenGL::ScanOutputShader::set_alpha(const float alpha) {
	shader_.set_uniform("alpha", GLfloat(alpha));
}

void OpenGL::ScanOutputShader::bind() {
	shader_.bind();
}
