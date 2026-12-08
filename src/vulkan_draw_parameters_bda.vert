#version 450
#extension GL_ARB_shader_draw_parameters : require
#extension GL_EXT_buffer_reference : require

layout(buffer_reference, std430, buffer_reference_align = 8) buffer Target
{
	uint value;
};

layout(buffer_reference, std430, buffer_reference_align = 8) readonly buffer AddressTable
{
	Target addresses[16];
};

layout(push_constant) uniform PushConstants
{
	AddressTable table;
} pc;

void main()
{
	uint index = uint(gl_BaseInstanceARB + gl_BaseVertexARB + gl_DrawIDARB);
	pc.table.addresses[index].value = index;
	gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
	gl_PointSize = 1.0;
}
