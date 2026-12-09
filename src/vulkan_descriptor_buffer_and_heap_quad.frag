#version 450

layout(location = 0) in vec4 in_color;
layout(set = 0, binding = 1, rgba8) uniform writeonly image2D target;

void main()
{
	imageStore(target, ivec2(gl_FragCoord.xy), in_color);
}
