
void S3D_DrawTriangleWireframes(S3D_Renderer* renderer, Vector3 ndc0, Vector3 ndc1, Vector3 ndc2, Color color0, Color color1 = BLANK, Color color2 = BLANK)
{
	Vector2i v0 = S3D_NDCToScreen(renderer, ndc0);
	Vector2i v1 = S3D_NDCToScreen(renderer, ndc1);
	Vector2i v2 = S3D_NDCToScreen(renderer, ndc2);

	S3D_DrawLine(renderer, v0.x, v0.y, v1.x, v1.y, color0);
	S3D_DrawLine(renderer, v1.x, v1.y, v2.x, v2.y, color0);
	S3D_DrawLine(renderer, v2.x, v2.y, v0.x, v0.y, color0);
}

void S3D_DrawMeshWireframes(S3D_Renderer* renderer, const S3D_Mesh& mesh, Matrix mvp, Color color)
{
	for (size_t i = 0; i < mesh.indices.size(); i += 3)
	{
		uint16_t index0 = mesh.indices[i + 0];
		uint16_t index1 = mesh.indices[i + 1];
		uint16_t index2 = mesh.indices[i + 2];

		Vector3 ndc0 = mesh.positions[index0];
		Vector3 ndc1 = mesh.positions[index1];
		Vector3 ndc2 = mesh.positions[index2];

		ndc0 = MatrixPerspectiveDivide(ndc0, mvp);
		ndc1 = MatrixPerspectiveDivide(ndc1, mvp);
		ndc2 = MatrixPerspectiveDivide(ndc2, mvp);

		S3D_DrawTriangleWireframes(renderer, ndc0, ndc1, ndc2, color);
	}
}

void S3D_DrawMeshWireframesColor(S3D_Renderer* renderer, const S3D_Mesh& mesh, Matrix mvp, const std::vector<Color>& colors)
{
	
}

void S3D_DrawMesh(S3D_Renderer* renderer, const S3D_Mesh& mesh, S3D_UniformData uniform, S3D_FragmentShader shader)
{	
	// Step 1. Transform all vertices
	std::vector<S3D_Vertex> vertices;
	vertices.resize(mesh.indices.size());
	for (size_t i = 0; i < vertices.size(); i++)
	{
		Vector3 position_local = mesh.positions[mesh.indices[i]];
		Vector3 normal_local = mesh.normals[mesh.indices[i]];
		Vector2 tcoord_local = mesh.tcoords[mesh.indices[i]];

		S3D_Vertex& v = vertices[i];
		v.position = position_local * uniform.world;
		v.normal = normal_local * uniform.normal;
		v.tcoord = tcoord_local;

		v.ndc = MatrixPerspectiveDivide(position_local, uniform.mvp);
		v.screen = S3D_NDCToScreen(renderer, v.ndc);
	}

	// 2. Calculate triangle bounding boxes
	std::vector<S3D_Rectangle> aabbs;
	aabbs.resize(vertices.size() / 3);
	for (size_t i = 0; i < aabbs.size(); i++)
	{
		Vector2i min = { 0, 0 };
		Vector2i max = { renderer->width - 1, renderer->height - 1 };

		S3D_Rectangle& aabb = aabbs[i];
		aabb.min = max;
		aabb.max = min;

		for (size_t j = 0; j < 3; j++)
		{
			S3D_Vertex& v = vertices[i * 3 + j];
			aabb.min = Vector2iMin(aabb.min, v.screen);
			aabb.max = Vector2iMax(aabb.max, v.screen);
		}

		aabb.min = Vector2iMax(min, aabb.min);
		aabb.max = Vector2iMin(max, aabb.max);
	}

	// Next class: see if face-culling and degenerate triangle culling fix the "black square" artifacts.

	// 3. RENDER!!!
	for (size_t i = 0; i < vertices.size(); i += 3)
	{
		const S3D_Vertex& v0 = vertices[i + 0];
		const S3D_Vertex& v1 = vertices[i + 1];
		const S3D_Vertex& v2 = vertices[i + 2];

		const S3D_Rectangle& aabb = aabbs[i / 3];
		for (int x = aabb.min.x; x <= aabb.max.x; x++)
		{
			for (int y = aabb.min.y; y <= aabb.max.y; y++)
			{
				Vector3 p = { x, y, 0.0f };
				Vector3 a = { v0.screen.x, v0.screen.y, 0.0f };
				Vector3 b = { v1.screen.x, v1.screen.y, 0.0f };
				Vector3 c = { v2.screen.x, v2.screen.y, 0.0f };
				Vector3 bc = Vector3Barycenter(p, a, b, c);

				bool low = bc.x < 0.0f || bc.y < 0.0f || bc.z < 0.0f;
				bool high = bc.x > 1.0f || bc.y > 1.0f || bc.z > 1.0f;
				if (low || high) continue;

				// Lab 5: Add depth test here!

				//For each pixel in the triangle :
				//1. Let x = ndc.z of v0 times the barycentric coordinate of vertex 0.

				float x2 = v0.ndc.z * bc.x;
				float y2 = v1.ndc.z * bc.y;
				float z = v2.ndc.z * bc.z;


				float incomingDepth = x2 + y2 + z;
				//depth_buffer is a float that tells us how far the pixel is from the camera
				float currentDepth = S3D_GetPixelDepth(renderer->depth_buffer, x, y);
				if (incomingDepth > currentDepth)
				{
					continue;
				}
				else
				{
					//currentDepth = incomingDepth;
					S3D_SetPixelDepth(renderer->depth_buffer, x, y, incomingDepth);
				}

					//2. Let y = ndc.z of v1 times the barycentric coordinate of vertex 1.
					//3. Let z = ndc.z of v2 times the barycentric coordinate of vertex 2.
					//4. Let depth = x + y + z
					//5. Discard the incoming pixel if its depth is greater than that of the current pixel in the depth buffer.
					//6. Otherwise, update the current pixel in the depth buffer to be equal to the incoming pixel depth and proceed with the render.

				


				Vector3 position = v0.position * bc.x + v1.position * bc.y + v2.position * bc.z;
				//Vector3 normal = v0.position * bc.x + v1.position * bc.y + v2.position * bc.z;
				Vector3 normal = v0.normal * bc.x + v1.normal * bc.y + v2.normal * bc.z;
				position = Vector3Clamp(position, Vector3Zeros, Vector3Ones);
				normal = Vector3Clamp(normal, Vector3Zeros, Vector3Ones);

				// Makes colors inaccurate but pretty:
				//normal *= 0.5f;
				//normal += Vector3Ones * 0.5f;

				//Color color_barycentric = ColorFromNormalized({ bc.x, bc.y, bc.z, 1.0f });
				//Color color_position = ColorFromNormalized({ position.x, position.y, position.z, 1.0f });
				Color color_normal = ColorFromNormalized({ normal.x, normal.y, normal.z, 1.0f });
				S3D_SetPixelColor(renderer->color_buffer, x, y, color_normal);
			}
		}
	}
}
