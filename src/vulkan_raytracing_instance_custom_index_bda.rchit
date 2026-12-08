#version 460
#extension GL_EXT_ray_tracing : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require

layout(buffer_reference, std430, buffer_reference_align = 4) buffer TargetBuffer
{
	uint value;
};

layout(buffer_reference, std430, buffer_reference_align = 8) readonly buffer AddressTable
{
	uvec2 targets[8];
};

layout(push_constant) uniform PushConstants
{
	AddressTable table;
} pc;

hitAttributeEXT vec2 attributes;

void main()
{
	uint custom_index = gl_InstanceCustomIndexEXT;
	TargetBuffer target = TargetBuffer(pc.table.targets[custom_index]);
	target.value = 0xc0000000u | custom_index;
}
