#version 450
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

layout(buffer_reference, std430, buffer_reference_align = 8) buffer AddressTable
{
	uint64_t addresses[2];
};

layout(push_constant) uniform PushConstants
{
	AddressTable table;
	uint64_t value;
} pc;

void main()
{
	pc.table.addresses[gl_VertexIndex] = pc.value;
	gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
	gl_PointSize = 1.0;
}
