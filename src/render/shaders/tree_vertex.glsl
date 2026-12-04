#version 330 core
// AI-assisted (docs/trees.md): vertex shader of the map's trees. Same outputs
// as shader_vertex.glsl, so shader_fragment.glsl lights them with the same
// Phong model. Differences: the Model matrix comes per instance (one tree per
// instance), the wind bends the crown, and each instance is drawn either as
// the near 3D tree or as the far billboard, never both.

layout (location = 0) in vec4 model_coefficients;
layout (location = 1) in vec4 normal_coefficients;
layout (location = 2) in vec2 texture_coefficients;
// One Model matrix per instance (locations 3 to 6, one column each), built on
// the CPU with Matrix_Translate * Matrix_Rotate_Y * Matrix_Scale.
layout (location = 3) in mat4 instance_model;

uniform mat4 view;
uniform mat4 projection;
uniform vec3 camera_position;

// Level of detail: near trees (closer than lod_distance) use the 3D mesh,
// far ones the billboard. lod_far is 0 while drawing the 3D mesh, 1 while
// drawing billboards. The test uses the instance, so a tree switches whole.
uniform float lod_distance;
uniform int lod_far;

// Wind (docs/wind.md). Same formula as WindOffset() in src/render/WindSway.cpp.
uniform float wind_time;
uniform vec2  wind_direction;
uniform float wind_amplitude;
uniform float wind_angular_frequency;
uniform float wind_wavenumber;
uniform float wind_flutter;
uniform float wind_flutter_frequency;

out vec4 position_world;
out vec4 position_model;
out vec4 normal;
out vec4 normal_model;
out vec2 texcoords;

void main()
{
    vec3 base = instance_model[3].xyz;                     // Trunk at ground level.
    vec3 middle = base + 0.5 * instance_model[1].xyz;      // Half the tree height up.
    bool near = distance(middle, camera_position) < lod_distance;
    if (near == (lod_far == 1))
    {
        // This instance belongs to the other level of detail: send the vertex
        // outside the clip volume so the whole triangle is discarded.
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        position_world = vec4(0.0); position_model = vec4(0.0);
        normal = vec4(0.0, 1.0, 0.0, 0.0); normal_model = vec4(0.0); texcoords = vec2(0.0);
        return;
    }

    vec4 world = instance_model * model_coefficients;

    // The unit tree goes from y=0 (base) to y=1 (top): the base stays rooted
    // and the top moves the most (bend = height^2).
    float v = clamp(model_coefficients.y, 0.0, 1.0);
    float bend = v * v;
    float phase = -wind_wavenumber * dot(world.xz, wind_direction);
    float sway = 0.7 * sin(wind_angular_frequency * wind_time + phase)
               + 0.3 * sin(2.3 * wind_angular_frequency * wind_time + 1.7 * phase);
    float crown = clamp((v - 0.4) / 0.6, 0.0, 1.0);
    float rustle = sin(wind_flutter_frequency * wind_time + 0.37 * world.x + 0.71 * world.z);
    world.xz += wind_direction * (wind_amplitude * bend * sway + wind_flutter * crown * rustle);

    // Camera-relative, as in shader_vertex.glsl (float precision far from the origin).
    vec4 camera_relative = vec4(mat3(view) * (world.xyz - camera_position), 1.0);
    gl_Position = projection * camera_relative;

    position_world = world;
    position_model = model_coefficients;

    // Normal matrix = inverse transpose of the Model matrix. For
    // T * R_y * S(w,h,w) that is R_y * S^-1 = mat3(M) * S^-2, with the squared
    // scale of each axis equal to the squared length of each column of M.
    vec3 squared = vec3(dot(instance_model[0].xyz, instance_model[0].xyz),
                        dot(instance_model[1].xyz, instance_model[1].xyz),
                        dot(instance_model[2].xyz, instance_model[2].xyz));
    normal = vec4(mat3(instance_model) * (normal_coefficients.xyz / squared), 0.0);
    normal_model = vec4(normal_coefficients.xyz, 0.0);
    texcoords = texture_coefficients;
}
