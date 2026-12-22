from pathlib import Path

import unreal

destination = '/Game/Arena'
source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'Intermediate' / 'FightClub'
tools = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
graph = unreal.MaterialEditingLibrary


def import_texture(name):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(source / f'T_{name}.tga'))
    task.set_editor_property('destination_path', destination)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    tools.import_asset_tasks([task])
    texture = editor.load_asset(f'{destination}/T_{name}')
    if not texture:
        raise RuntimeError(f'Missing texture for {name}')
    if name in ('Overlay', 'Dojo', 'Tatami', 'DojoWood', 'DojoWoodN', 'DojoWashi', 'DojoSky'):
        texture.set_editor_property('never_stream', True)
    if name == 'DojoWoodN':
        texture.set_editor_property('srgb', False)
        texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
    if name == 'Tatami':
        texture.set_editor_property('srgb', False)
        texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    if name == 'Overlay':
        texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    if not editor.save_loaded_asset(texture, only_if_is_dirty=True):
        raise RuntimeError(f'Cannot save {name} texture')
    return texture


def overlay(result, texture):
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    result.set_editor_property('two_sided', True)
    sample = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -640, 0)
    sample.set_editor_property('texture', texture)
    uv = graph.create_material_expression(result, unreal.MaterialExpressionTextureCoordinate, -640, 240)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -640, -240)
    coverage = graph.create_material_expression(result, unreal.MaterialExpressionCustom, -270, 0)
    inputs = []
    for name in ('Field', 'Coords', 'Opacity'):
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        inputs.append(pin)
    coverage.set_editor_property('inputs', inputs)
    coverage.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    coverage.set_editor_property('code', 'float width = clamp(0.61 * fwidth(Field), 0.016, 0.38); return Opacity * (Coords.x < -0.5 ? 1.0 : smoothstep(0.5-width, 0.5+width, Field));')
    if not all((graph.connect_material_expressions(sample, 'A', coverage, 'Field'),
                graph.connect_material_expressions(uv, '', coverage, 'Coords'),
                graph.connect_material_expressions(color, 'A', coverage, 'Opacity'),
                graph.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                graph.connect_material_property(coverage, '', unreal.MaterialProperty.MP_OPACITY))):
        raise RuntimeError('Cannot wire the HUD material')


def surface(result, name, texture):
    sample = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -600, -180)
    sample.set_editor_property('texture', texture)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -600, 150)
    multiply = graph.create_material_expression(result, unreal.MaterialExpressionMultiply, -280, 0)
    if not all((graph.connect_material_expressions(sample, '', multiply, 'A'),
                graph.connect_material_expressions(color, '', multiply, 'B'),
                graph.connect_material_property(multiply, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS))):
        raise RuntimeError(f'Cannot wire M_{name}')


def dojo_wood_material(result, diffuse_tex, normal_tex):
    node, custom = material_nodes(result)
    diff = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -780, -240)
    diff.set_editor_property('texture', diffuse_tex)
    norm = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -780, 60)
    norm.set_editor_property('texture', normal_tex)
    norm.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -780, 320)
    # Modulate base color and compute wood-grain roughness variation (satin planks, rougher seams/pores)
    pins = [('Tex', diff, ''), ('Tint', color, ''), ('Rough', color, 'A')]
    outputs = [('OutRough', unreal.CustomMaterialOutputType.CMOT_FLOAT1)]
    wood = custom(pins, outputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        float lum = dot(Tex, float3(0.30, 0.59, 0.11));
        float pore = saturate(1.0 - lum * 1.9);
        OutRough = clamp(lerp(0.24, 0.86, Rough) + pore * 0.22 - 0.06, 0.18, 0.94);
        return Tex * Tint;
        """, -420, -40)
    if not all((graph.connect_material_property(wood, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(wood, 'OutRough', unreal.MaterialProperty.MP_ROUGHNESS),
                graph.connect_material_property(norm, '', unreal.MaterialProperty.MP_NORMAL))):
        raise RuntimeError('Cannot wire M_DojoWood')


def dojo_glow_material(result, washi_tex):
    node, custom = material_nodes(result)
    washi = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -780, -120)
    washi.set_editor_property('texture', washi_tex)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -780, 180)
    pins = [('Washi', washi, ''), ('Tint', color, ''), ('Glow', color, 'A')]
    outputs = [('Emissive', unreal.CustomMaterialOutputType.CMOT_FLOAT3)]
    lit = custom(pins, outputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        float boost = pow(saturate(Glow), 1.45) * 3.4;
        Emissive = Washi * Tint * boost;
        return Washi * Tint * 0.62;
        """, -420, 0)
    rough = graph.create_material_expression(result, unreal.MaterialExpressionConstant, -420, 220)
    rough.set_editor_property('r', 0.82)
    if not all((graph.connect_material_property(lit, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(lit, 'Emissive', unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                graph.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS))):
        raise RuntimeError('Cannot wire M_DojoGlow')


def dojo_metal_material(result):
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -520, 0)
    metal = graph.create_material_expression(result, unreal.MaterialExpressionConstant, -520, 220)
    metal.set_editor_property('r', 0.88)
    if not all((graph.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(metal, '', unreal.MaterialProperty.MP_METALLIC),
                graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS))):
        raise RuntimeError('Cannot wire M_DojoMetal')


def dojo_rays_material(result):
    result.set_editor_property('two_sided', True)
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    node, custom = material_nodes(result)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -240)
    color = node(unreal.MaterialExpressionVertexColor, -80)
    eye = node(unreal.MaterialExpressionCameraVectorWS, 80)
    norm = node(unreal.MaterialExpressionVertexNormalWS, 240)
    pins = [('Coords', uv, ''), ('Tint', color, ''), ('Alpha', color, 'A'), ('Eye', eye, ''), ('Normal', norm, '')]
    shaft = custom(pins, [], unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        float edgeU = sin(3.14159265 * saturate(Coords.x));
        edgeU = pow(edgeU, 1.8);
        float edgeV = smoothstep(0.0, 0.22, Coords.y) * (1.0 - smoothstep(0.48, 1.0, Coords.y));
        float facing = pow(abs(dot(normalize(Eye), normalize(Normal))), 1.5);
        return Tint * (Alpha * edgeU * edgeV * facing * 0.42);
        """, -460, 0)
    if not graph.connect_material_property(shaft, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Cannot wire M_DojoRays')


def material_nodes(result):
    def node(kind, y, name=None):
        made = graph.create_material_expression(result, kind, -1100, y)
        if name:
            made.set_editor_property('parameter_name', name)
        return made

    def custom(pins, outputs, kind, code, x, y):
        made = graph.create_material_expression(result, unreal.MaterialExpressionCustom, x, y)
        inputs = []
        for key, _, _ in pins:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', key)
            inputs.append(pin)
        extra = []
        for key, shape in outputs:
            pin = unreal.CustomOutput()
            pin.set_editor_property('output_name', key)
            pin.set_editor_property('output_type', shape)
            extra.append(pin)
        made.set_editor_property('inputs', inputs)
        made.set_editor_property('additional_outputs', extra)
        made.set_editor_property('output_type', kind)
        made.set_editor_property('code', code)
        for key, source, channel in pins:
            if not graph.connect_material_expressions(source, channel, made, key):
                raise RuntimeError(f'Cannot wire {key}')
        return made

    return node, custom


def tatami(result, texture):
    node, custom = material_nodes(result)
    result.set_editor_property('tangent_space_normal', False)
    relief = node(unreal.MaterialExpressionTextureObject, -300)
    relief.set_editor_property('texture', texture)
    relief.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    coords = node(unreal.MaterialExpressionTextureCoordinate, -150)
    view = node(unreal.MaterialExpressionCameraVectorWS, 0)
    normal = node(unreal.MaterialExpressionVertexNormalWS, 150)
    light = node(unreal.MaterialExpressionVertexColor, 300)
    pins = [('Weave', relief, ''), ('Coords', coords, ''), ('Eye', view, ''), ('MatNormal', normal, ''), ('LightTint', light, '')]
    outputs = [('SurfaceNormal', unreal.CustomMaterialOutputType.CMOT_FLOAT3), ('Roughness', unreal.CustomMaterialOutputType.CMOT_FLOAT1)]
    vinyl = custom(pins, outputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        struct Panel {
            float hash(float2 p) {
                float3 q = frac(p.xyx*float3(.1031,.1030,.0973));
                q += dot(q,q.yzx+33.33);
                return frac((q.x+q.y)*q.z);
            }
            float mottle(float2 p) {
                float2 f = frac(p), cell = floor(p);
                f *= f*(3.-2.*f);
                return lerp(lerp(hash(cell), hash(cell+float2(1,0)), f.x),
                    lerp(hash(cell+float2(0,1)), hash(cell+1.), f.x), f.y) - .5;
            }
            float2 edge(float2 mm) {
                mm.x += 1000. * floor(mm.y / 1000.);
                float2 span = float2(2000., 1000.);
                return (frac(mm / span + .5) - .5) * span;
            }
        } pad;
        float2 origin = Coords * 12000.;
        float2 dx = ddx(origin) / 200., dy = ddy(origin) / 200.;
        float2 pixel = max(fwidth(origin), .01);
        float2 ray = float2(-Eye.y, Eye.x) / max(Eye.z, .16);
        float2 gap = abs(pad.edge(origin));
        bool nearEdge = min(gap.x, gap.y) < 20.;
        float range = nearEdge ? 2.22 : .32;
        float acrossRibs = 200. * length(float2(dx.y, dy.y));
        float grain = 1. - smoothstep(.85, 2.45, acrossRibs);
        float depth = 0.;
        if (nearEdge || grain > 0.) {
            float previous = .32 * Texture2DSampleGrad(Weave, WeaveSampler, origin / 200., dx, dy).r;
            previous += 1.9 * (1. - smoothstep(.35, 5.2, min(gap.x, gap.y)));
            int steps = nearEdge ? 12 : 5;
            float stride = range / steps;
            [loop] for (int i=1; i<=steps; ++i) {
                float travel = i * stride;
                float2 probe = origin + ray * travel;
                float2 edge = abs(pad.edge(probe));
                float field = .32 * Texture2DSampleGrad(Weave, WeaveSampler, probe / 200., dx, dy).r;
                float delta = field + 1.9 * (1. - smoothstep(.35, 5.2, min(edge.x, edge.y))) - travel;
                if (delta <= 0.) {
                    depth = travel - stride * (-delta) / max(previous - delta, .0001);
                    break;
                }
                previous = delta;
            }
        }
        float2 sampleMM = origin + ray * depth * max(grain, 1. - smoothstep(7., 18., min(gap.x, gap.y)));
        float4 emboss = Texture2DSampleGrad(Weave, WeaveSampler, sampleMM / 200., dx*.88, dy*.88);
        float nap = pad.mottle(sampleMM/11.) * (1. - smoothstep(6., 26., max(pixel.x, pixel.y)));
        float wear = pad.mottle(sampleMM/84.)*.6 + pad.mottle(sampleMM/27.)*.4;
        float2 edge = pad.edge(sampleMM);
        float2 width = 4.6 + .46 * pixel;
        float2 recess = (1. - smoothstep(.35, width, abs(edge))) * (5.2 / width);
        float groove = max(recess.x, recess.y);
        float2 contour = saturate((abs(edge) - .35) / (width - .35));
        float2 slope = -sign(edge) * contour * (1.-contour) * (11.4 / (width - .35)) * (5.2 / width);
        float grainX = sampleMM.x / 25.;
        float land = 1. - smoothstep(.0, .085 + .45*pixel.x/25., abs(frac(grainX+.5)-.5));
        land *= 2.1 / (2.1 + .45*pixel.x) * (1. - smoothstep(10., 24., pixel.x));
        slope += (emboss.gb * 255. - 128.) / 127.5 * grain;
        slope.x += .044 * sin(6.2831853 * grainX) * (1. - smoothstep(6., 15., pixel.x));
        SurfaceNormal = normalize(MatNormal + float3(-slope.y, slope.x, 0.));
        float radius = length(origin - 6000.);
        float aa = max(1., .5 * fwidth(radius));
        float3 dye = lerp(float3(.286,.378,.374), float3(.029,.044,.059), smoothstep(2745.-aa, 2745.+aa, radius));
        float stripe = smoothstep(2775.-aa, 2775.+aa, radius) - smoothstep(2835.-aa, 2835.+aa, radius);
        dye = lerp(dye, float3(.69,.62,.42), stripe);
        float2 tile = floor((sampleMM + float2(1000.*floor(sampleMM.y/1000.),0.)) / float2(2000.,1000.));
        float batch = frac(dot(tile,float2(.61803,.41421))) - .5;
        float polish = 1.-smoothstep(900.,2740.,radius);
        float fiber = (.43-emboss.r)*grain;
        Roughness = clamp(.60 + batch*.06 - polish*.075 - fiber*.22 + (emboss.a-.5)*.32
                          + .20*groove + .10*land + .15*wear + .16*nap, .36, .89);
        float tone = 1. + .092*batch + .29*fiber + (emboss.a-.5)*.15 - .089*land + .098*wear + .13*nap;
        return LightTint.rgb * dye * tone * (1. - .68*groove);
        """, -520, 0)
    for name, prop in [('', unreal.MaterialProperty.MP_BASE_COLOR), ('SurfaceNormal', unreal.MaterialProperty.MP_NORMAL),
                       ('Roughness', unreal.MaterialProperty.MP_ROUGHNESS)]:
        if not graph.connect_material_property(vinyl, name, prop):
            raise RuntimeError(f'Cannot connect tatami {name}')


def fluids(result):
    graph.set_base_material_usage(result, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    result.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    result.set_editor_property('tangent_space_normal', False)

    node, custom = material_nodes(result)

    def carried(kind, y):
        value = graph.create_material_expression(result, unreal.MaterialExpressionVertexInterpolator, -960, y)
        if not graph.connect_material_expressions(node(kind, y), '', value, ''):
            raise RuntimeError('Cannot carry the rest pose')
        return value

    rest = carried(unreal.MaterialExpressionPreSkinnedPosition, -400)
    facing = carried(unreal.MaterialExpressionPreSkinnedNormal, -300)
    pins = [('Rest', rest, ''), ('Facing', facing, '')]
    for index, key in enumerate(('Sweat', 'Cloth', 'Height')):
        pins.append((key, node(unreal.MaterialExpressionScalarParameter, -200 + 90 * index, key), ''))
    for group, key in enumerate(('Stain', 'Smear', 'Side')):
        for index in range(12):
            source = node(unreal.MaterialExpressionVectorParameter, 100 + 200 * (12 * group + index), f'{key}{index}')
            source.set_editor_property('default_value', unreal.LinearColor(0, 0, 0, 0))
            join = graph.create_material_expression(result, unreal.MaterialExpressionAppendVector, -850, 100 + 200 * (12 * group + index))
            if not all((graph.connect_material_expressions(source, '', join, 'A'),
                        graph.connect_material_expressions(source, 'A', join, 'B'))):
                raise RuntimeError(f'Cannot read {key}{index}')
            pins.append((f'{key}{index}', join, ''))
    lists = ''.join(f'float4 {key}[12]={{{",".join(f"{key}{index}" for index in range(12))}}};' for key in ('Stain', 'Smear', 'Side'))
    layer = custom(pins, [('Alpha', unreal.CustomMaterialOutputType.CMOT_FLOAT1), ('Gloss', unreal.CustomMaterialOutputType.CMOT_FLOAT2),
                          ('Bead', unreal.CustomMaterialOutputType.CMOT_FLOAT1)], unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        struct Field {
            float hash(float3 p) { p = frac(p * .3183099 + .1); p *= 17.; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
            float noise(float3 x) {
                float3 i = floor(x), f = frac(x);
                f = f * f * (3. - 2. * f);
                return lerp(lerp(lerp(hash(i), hash(i + float3(1, 0, 0)), f.x), lerp(hash(i + float3(0, 1, 0)), hash(i + float3(1, 1, 0)), f.x), f.y),
                            lerp(lerp(hash(i + float3(0, 0, 1)), hash(i + float3(1, 0, 1)), f.x), lerp(hash(i + float3(0, 1, 1)), hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
            }
        } field;
        """ + lists + """
        float grain = field.noise(Rest * 2.3);
        float cover = 0, sheen = 0, pool = 0;
        for (int index = 0; index < 12; index++) {
            float radius = Stain[index].w;
            if (radius <= 0) continue;
            float3 normal = Side[index].xyz;
            float3 offset = Rest - Stain[index].xyz;
            float depth = dot(offset, normal);
            float3 flat = offset - normal * depth;
            float3 trail = Smear[index].xyz - normal * dot(Smear[index].xyz, normal);
            float along = saturate(dot(flat, trail) / max(dot(trail, trail), .0001));
            float width = radius * (1. + .36 * Cloth) * lerp(1., .58, along * saturate(length(trail) / radius)) * (.62 + .76 * grain);
            float reach = length(flat - trail * along);
            float spot = 1. - smoothstep(width * .42, width, reach);
            spot *= smoothstep(-5., -3.5, depth) * (1. - smoothstep(3., 4.5, depth)) * smoothstep(.2, .55, dot(Facing, normal));
            float wet = Side[index].w / (1. + Smear[index].w * (.18 + 2.5 * Cloth));
            cover = max(cover, spot);
            sheen = max(sheen, spot * wet);
            pool = max(pool, spot * (1. - smoothstep(0., width * .6, reach)) * Side[index].w);
        }
        float level = Rest.z / max(Height, 1.);
        float zone = lerp(.5, 1., smoothstep(.5, .62, level));
        float patch = .62 + .76 * field.noise(Rest * .12);
        float damp = saturate(Sweat * 1.3 * zone * patch);
        float run = smoothstep(.7, .78, field.noise(float3(Rest.xy * 1.7, Rest.z * .13))) * saturate((Sweat - .5) * 3.) * zone;
        float3 cells = Rest / .42;
        float3 cell = floor(cells);
        float3 centre = float3(field.hash(cell + 11.), field.hash(cell + 23.), field.hash(cell + 37.)) * .5 + .25;
        float drop = saturate(1. - length(frac(cells) - centre) / (.16 + .2 * field.hash(cell + 7.)));
        drop *= step(field.hash(cell + 3.), saturate((Sweat * zone - .28) * 1.25));
        drop *= saturate(1.6 - length(fwidth(Rest)) / .22);
        float skin = (1. - Cloth) * (1. - cover);
        float film = max(damp, run);
        float fresh = cover > 0 ? sheen / cover : 0;
        Bead = skin * (drop * drop * (3. - 2. * drop) * .06 + run * .02) + cover * pool * .03;
        Gloss = float2(max(sheen * .62, skin * (film * .34 + drop * .34)), lerp(lerp(lerp(.46, .22, film), .07, drop), lerp(.62, .14, fresh), cover));
        float chest = smoothstep(.62, .72, level) * (1. - .3 * smoothstep(.86, .9, level));
        float soak = smoothstep(.5, 1., Sweat * (.35 + .65 * chest) * (.55 + .9 * field.noise(Rest * .07)));
        Alpha = cover * .94 + Cloth * soak * .2 * (1. - cover);
        float3 pigment = lerp(float3(.074, .006, .008), float3(.17, .004, .007), fresh) * (1. - .45 * pool);
        return pigment * lerp(1., .55, Cloth) * cover * .94;
        """, -500, 0)
    place = node(unreal.MaterialExpressionWorldPosition, -700)
    normal = node(unreal.MaterialExpressionVertexNormalWS, -600)
    relief = custom([('Height', layer, 'Bead'), ('Place', place, ''), ('Normal', normal, '')], [], unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
        float3 up = normalize(Normal);
        float3 across = ddx(Place), down = ddy(Place);
        float3 first = cross(down, up), second = cross(up, across);
        float area = dot(across, first);
        float3 slope = sign(area) * (ddx(Height) * first + ddy(Height) * second);
        return normalize(abs(area) * up - slope);
        """, -160, 300)
    parts = []
    for channel, y in (('R', 80), ('G', 160)):
        mask = graph.create_material_expression(result, unreal.MaterialExpressionComponentMask, -160, y)
        mask.set_editor_property('r', channel == 'R')
        mask.set_editor_property('g', channel == 'G')
        mask.set_editor_property('b', False)
        mask.set_editor_property('a', False)
        if not graph.connect_material_expressions(layer, 'Gloss', mask, ''):
            raise RuntimeError('Cannot split the gloss')
        parts.append(mask)
    if not all((graph.connect_material_property(layer, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(layer, 'Alpha', unreal.MaterialProperty.MP_OPACITY),
                graph.connect_material_property(parts[0], '', unreal.MaterialProperty.MP_SPECULAR),
                graph.connect_material_property(parts[1], '', unreal.MaterialProperty.MP_ROUGHNESS),
                graph.connect_material_property(relief, '', unreal.MaterialProperty.MP_NORMAL))):
        raise RuntimeError('Cannot wire the fluid layer')


def material(name):
    no_tex = ('Clay', 'Marks', 'Fluids', 'Spray', 'DojoMetal', 'DojoRays')
    tex_name = 'DojoWashi' if name == 'DojoGlow' else name
    texture = import_texture(tex_name) if name not in no_tex else None
    extra_norm = import_texture('DojoWoodN') if name == 'DojoWood' else None
    path = f'{destination}/M_{name}'
    if editor.does_asset_exist(path):
        result = editor.load_asset(path)
        graph.delete_all_material_expressions(result)
    else:
        result = tools.create_asset(f'M_{name}', destination, unreal.Material, unreal.MaterialFactoryNew())
    if name == 'Overlay':
        overlay(result, texture)
    elif name == 'Tatami':
        tatami(result, texture)
    elif name in ('Harbor', 'DojoSky'):
        result.set_editor_property('two_sided', True)
        result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        sky = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -360, 0)
        sky.set_editor_property('texture', texture)
        if not graph.connect_material_property(sky, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError(f'Cannot wire {name}')
    elif name == 'DojoWood':
        dojo_wood_material(result, texture, extra_norm)
    elif name == 'DojoGlow':
        dojo_glow_material(result, texture)
    elif name == 'DojoMetal':
        dojo_metal_material(result)
    elif name == 'DojoRays':
        dojo_rays_material(result)
    elif name == 'Marks':
        result.set_editor_property('two_sided', True)
        color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -300, 0)
        graph.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
        graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS)
    elif name == 'Fluids':
        fluids(result)
    elif name == 'Spray':
        result.set_editor_property('two_sided', True)
        result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
        color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -420, 0)
        glint = graph.create_material_expression(result, unreal.MaterialExpressionMultiply, -180, 0)
        if not all((graph.connect_material_expressions(color, '', glint, 'A'),
                    graph.connect_material_expressions(color, 'A', glint, 'B'),
                    graph.connect_material_property(glint, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR))):
            raise RuntimeError('Cannot wire the spray')
    elif name == 'Clay':
        graph.set_base_material_usage(result, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        result.set_editor_property('two_sided', True)
        color = graph.create_material_expression(result, unreal.MaterialExpressionConstant3Vector, -260, 0)
        color.set_editor_property('constant', unreal.LinearColor(0.39, 0.395, 0.40, 1))
        graph.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        surface(result, name, texture)
    errors = graph.recompile_material(result)
    if errors:
        raise RuntimeError(f'Cannot compile M_{name}: {errors}')
    if not editor.save_loaded_asset(result, only_if_is_dirty=False):
        raise RuntimeError(f'Cannot save M_{name}')


for asset in ('Ring', 'Tatami', 'Dojo', 'DojoWood', 'DojoGlow', 'DojoMetal', 'DojoSky', 'DojoRays', 'Overlay', 'Harbor', 'Clay', 'Marks', 'Fluids', 'Spray'):
    material(asset)
