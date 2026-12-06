#version 330 core
// AI-assisted OBJ/MTL shading: imported UVs, diffuse colors and alpha.
in vec4 position_world;
in vec4 position_model;
in vec4 normal;
in vec2 texcoords;
in vec4 normal_model;
uniform mat4 view;
uniform vec3 material_diffuse;
uniform float material_opacity;
uniform bool has_diffuse_texture;
uniform sampler2D diffuse_texture;
uniform vec3 camera_position;
uniform int procedural_surface;
uniform float alpha_cutoff;
// AI-assisted (docs/surface-detail.md): image for materials without UVs or
// without an image of their own (or over a flat one), projected along the
// three model axes and multiplied into the colour.
uniform int detail_kind;            // 0: none.
uniform sampler2D detail_texture;   // Texture unit 1.
uniform float detail_tile;          // Metres per repetition of the image.
uniform float detail_strength;      // 0: plain colour, 1: full contrast.
out vec4 color;

float surfaceDetail(vec3 p)
{
    // Object-local detail stays attached to the model; fade subpixel frequencies.
    float frequency = procedural_surface == 2 ? 4.0 : procedural_surface == 3 ? 22.0 : 10.0;
    vec3 q = p*frequency;
    float filtered = 1.0-smoothstep(0.25,1.0,length(fwidth(q)));
    float grain = sin(q.x*1.7+sin(q.z*1.3))*sin(q.y*2.1+q.z*2.9);
    return 0.98+0.02*grain*filtered;
}

// Triplanar mapping: sample the image on the YZ, XZ and XY planes of the
// model and blend by how much the surface faces each axis. Model space keeps
// the image attached to the aircraft and in metres, so it never stretches.
float detailFactor(vec3 p, vec3 n)
{
    vec3 w = abs(n);
    w = w * w * w * w;                  // Sharper blend near the dominant axis.
    w /= max(w.x + w.y + w.z, 1e-5);
    vec3 q = p / detail_tile;
    vec3 sampleColor = w.x * texture(detail_texture, q.zy).rgb
                     + w.y * texture(detail_texture, q.xz).rgb
                     + w.z * texture(detail_texture, q.xy).rgb;
    // Divide by the image's mean (its smallest mipmap): the image only adds
    // light and dark detail; the hue stays the material's own Kd.
    vec3 mean = textureLod(detail_texture, vec2(0.5), 16.0).rgb;
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    float ratio = dot(sampleColor, luma) / max(dot(mean, luma), 1e-3);
    return mix(1.0, ratio, detail_strength);
}

void main()
{
    vec4 texel = has_diffuse_texture ? texture(diffuse_texture,texcoords) : vec4(1.0);
    if(!has_diffuse_texture && procedural_surface != 0)
        texel = vec4(vec3(surfaceDetail(position_model.xyz)),1.0);
    vec3 albedo = material_diffuse;
    if(detail_kind != 0)   // Uniform branch: texture derivatives stay defined.
    {
        vec3 nm = dot(normal_model.xyz, normal_model.xyz) > 1e-8 ? normalize(normal_model.xyz) : vec3(0.0, 1.0, 0.0);
        // Multiplies the material's own image (or white when it has none).
        texel.rgb *= detailFactor(position_model.xyz, nm);
        // Near-black materials would hide any texture: keep a dark minimum.
        if(!has_diffuse_texture) albedo = max(albedo, vec3(0.05));
    }
    float alpha = texel.a * material_opacity;
    if(alpha < alpha_cutoff) discard;
    vec3 n = normalize(normal.xyz);
    if(!gl_FrontFacing) n = -n;
    vec3 sun = normalize(vec3(-0.4,0.85,-0.3));
    vec3 camera = camera_position;
    vec3 v = normalize(camera-position_world.xyz);
    float diffuse = max(dot(n,sun),0.0);
    // FONTE (Phong reflection model): KhronosGroup/glTF,
    // extensions/1.0/Khronos/KHR_materials_common/README.md#phong
    // sun points toward the light; reflect the incoming direction instead.
    vec3 reflected = reflect(-sun,n);
    float specular = diffuse > 0.0 ? pow(max(dot(reflected,v),0.0),8.0) : 0.0;
    vec3 lit = albedo * texel.rgb * (0.35+0.65*diffuse) + 0.04*specular;
    vec3 displayColor = pow(max(lit,vec3(0)),vec3(1.0/2.2));
    // AI-assisted (branch teste-distancia): haze from 2 km, fully sky-coloured
    // at 10 km, just before the far plane (CameraPose::farPlane, 10.5 km), so
    // the chunks the far plane cuts off vanish into the sky instead of popping.
    float fog = smoothstep(2000.0,10000.0,length(camera-position_world.xyz));
    color = vec4(mix(displayColor,vec3(0.60,0.76,0.90),fog),alpha);
}
