#version 450

// [HM1] Post-process full-screen triangle. Empty vertex input; gl_VertexIndex
// generates a full-screen triangle via vkCmdDraw(3,1,0,0).

layout (location = 0) out vec2 outUV;

void main()
{
	// Full-screen triangle: 3 vertices, no VBO.
	vec2 pos[3] = vec2[](
		vec2(-1.0, -1.0),
		vec2( 3.0, -1.0),
		vec2(-1.0,  3.0)
	);
	outUV = pos[gl_VertexIndex] * 0.5 + 0.5;
	outUV.y = 1.0 - outUV.y;  // Vulkan clip-space Y is down; flip to texture V up
	gl_Position = vec4(pos[gl_VertexIndex], 0.0, 1.0);
}
