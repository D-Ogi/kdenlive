# Shader Effect JSON Guide

Guide for writing AE-compatible GPU shader effect JSON files for the Kdenlive fork.

## 1. Overview

Each `ae_*.json` file in this directory defines one GPU shader effect. On startup, `loadAeJsonEffects()` in `effectsrepository.cpp` scans for files matching `ae_*.json`, parses them, and registers them as Kdenlive effects backed by the `placebo.shader` MLT service.

- Each JSON bundles shader code (libplacebo HOOK syntax, fork-extended format) with UI parameter definitions.
- Parameters declared in the JSON `params` array generate Kdenlive UI widgets (sliders, dropdowns).
- Parameters declared inside the shader string with `//!PARAM` directives are parsed by `ShaderParamParser` when the shader is opened in the shader editor.
- Effects with `"status": "implemented"` are loaded; any other status value is skipped.

## 2. JSON Structure

All fields are required unless noted:

```json
{
  "matchName": "ADBE Effect Name",
  "effectId": "ae.effect_id",
  "displayName": "Human-Readable Name",
  "description": "One-line description of what the effect does.",
  "author": "D-Ogi",
  "category": "Category",
  "status": "implemented",
  "shader": "...shader code as single string with \\n...",
  "params": [...]
}
```

| Field | Purpose |
|-------|---------|
| `matchName` | AE internal effect name (used by AEP import mapper) |
| `effectId` | Unique Kdenlive effect ID, conventionally `ae.<snake_case>` |
| `displayName` | Name shown in the Kdenlive effect list |
| `description` | Tooltip text |
| `author` | Author name |
| `category` | Effect category: `Generate`, `Blur & Sharpen`, `Channel`, `Color Correction`, `Stylize`, `Noise & Grain`, etc. |
| `status` | Must be `"implemented"` to be loaded. Use `"stub"` or `"planned"` for unfinished effects. |
| `shader` | Complete shader source as a single JSON string (newlines encoded as `\n`) |
| `params` | Array of parameter objects defining the Kdenlive UI controls |

## 3. Shader Format

Our fork uses a modified libplacebo HOOK syntax. The key difference from standard mpv/libplacebo: **parameter blocks come FIRST, before `//!HOOK`**, and parameter declarations use a separate `//!TYPE` directive.

### Full shader template

```
//!PARAM param_name
//!DESC Human-readable description
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 100.0
50.0

//!PARAM another_param
//!DESC Another parameter
//!TYPE DYNAMIC float
//!MINIMUM 0.0
//!MAXIMUM 1.0
0.5

//!HOOK MAIN
//!BIND HOOKED
//!DESC Effect Display Name

vec4 hook() {
    vec4 color = HOOKED_texOff(vec2(0.0));
    // ... shader logic using param_name, another_param ...
    return color;
}
```

### Directive reference

| Directive | Position | Description |
|-----------|----------|-------------|
| `//!PARAM name` | Before HOOK | Declares a parameter. Value is the variable name only (no type keyword). |
| `//!DESC text` | After PARAM | Human-readable label for the parameter. |
| `//!TYPE DYNAMIC float` | After PARAM | Always use `DYNAMIC float`. No `int` support in the type system. |
| `//!MINIMUM val` | After PARAM | Minimum allowed value. |
| `//!MAXIMUM val` | After PARAM | Maximum allowed value. |
| *(bare number)* | After MAXIMUM | Default value on its own line. Required. |
| `//!HOOK MAIN` | After all PARAMs | Marks the start of the shader body. |
| `//!BIND HOOKED` | After HOOK | Binds the input texture. |
| `//!DESC text` | After HOOK | Effect name shown in the shader editor UI. |

### Texture sampling functions

| Function | Description |
|----------|-------------|
| `HOOKED_texOff(vec2(0.0))` | Sample the current pixel |
| `HOOKED_texOff(vec2(dx, dy))` | Sample at pixel offset (dx, dy) from current pixel |
| `HOOKED_tex(uv)` | Sample at arbitrary normalized UV coordinate |
| `HOOKED_pos` | Current pixel position as normalized UV in [0, 1] |
| `HOOKED_size` | Texture dimensions in pixels (vec2) |
| `HOOKED_pt` | Pixel size = 1.0 / HOOKED_size (vec2) |

### Integer-like parameters

GLSL `int` variables work in the shader code itself, but the `//!TYPE` directive only supports `float`. For parameters that act as integers (dropdown selections, enum modes), declare them as `float` in the PARAM block and use threshold comparison in the shader:

```glsl
// Correct: threshold comparison
if (blend_mode > 1.5) { ... }

// Wrong: exact float comparison (fragile)
if (blend_mode == 2.0) { ... }
```

For JSON effects that use the `"list"` param type, you can declare the shader variable as `int` directly since the JSON params array controls the UI, not the `//!TYPE` directive. In that case, `==` comparison is fine:

```glsl
if (ramp_shape == 1) { /* linear */ }
else { /* radial */ }
```

## 4. Param Types in JSON

The `params` array supports two parameter types:

### Animated slider (numeric)

```json
{
  "name": "blurriness",
  "displayName": "Blurriness",
  "type": "animated",
  "min": 0,
  "max": 250,
  "default": 10,
  "decimals": 1,
  "suffix": "%"
}
```

| Field | Description |
|-------|-------------|
| `name` | Must match the shader variable name exactly |
| `displayName` | Label shown in the Kdenlive effect panel |
| `type` | `"animated"` -- enables keyframing and expression support |
| `min`, `max` | Slider range (must match `//!MINIMUM` / `//!MAXIMUM` in shader) |
| `default` | Default value (number) |
| `decimals` | Decimal places shown in UI (0 for integer-like, 1-3 for floats) |
| `suffix` | Unit suffix displayed after the value (`"%"`, `"px"`, or `""`) |

### Dropdown list

```json
{
  "name": "blend_mode",
  "displayName": "Blend Mode",
  "type": "list",
  "default": "1",
  "paramlist": "1;2;3",
  "paramlistdisplay": "Screen,Add,Multiply"
}
```

| Field | Description |
|-------|-------------|
| `name` | Must match the shader variable name |
| `displayName` | Label shown in the Kdenlive effect panel |
| `type` | `"list"` |
| `default` | Default value as string (must be one of the `paramlist` values) |
| `paramlist` | Semicolon-separated numeric values passed to the shader |
| `paramlistdisplay` | Comma-separated human-readable labels (same order as `paramlist`) |

### Color picker

```json
{
  "name": "shadow",
  "displayName": "Shadow Color",
  "type": "color",
  "default": [0, 0, 0]
}
```

| Field | Description |
|-------|-------------|
| `name` | Base name. The shader must declare `<name>_r`, `<name>_g`, `<name>_b` as separate `//!PARAM` entries (0-255 range). |
| `displayName` | Label shown next to the color swatch in the Kdenlive effect panel |
| `type` | `"color"` |
| `default` | RGB array `[R, G, B]` with values 0-255 |
| `alpha` | *(optional)* Set to `true` to show an alpha slider in the color picker |

**How it works:** The C++ loader converts the JSON `"color"` type into an XML `<parameter type="color">` with a hex default (`0xRRGGBBff`). Kdenlive shows a native color picker widget. When the user picks a color, the MLT property `shader_param.<name>` is set to a hex string (e.g., `"0xff0000ff"`). The C filter (`filter_placebo_shader.c`) detects the hex format and distributes R, G, B values to the shader params `<name>_r`, `<name>_g`, `<name>_b`.

**Naming convention:** If the JSON color param is named `"shadow"`, the shader must declare `shadow_r`, `shadow_g`, `shadow_b`. These shader params should NOT appear in the JSON `params` array — only the combined color entry.

## 5. Complex Example: AE Ramp (Gradient)

This effect demonstrates list params, position params, color params, percentage params, utility functions, and multiple GLSL code paths.

```json
{
  "matchName": "ADBE Ramp",
  "effectId": "ae.ramp",
  "displayName": "AE Ramp (Gradient)",
  "description": "GPU gradient ramp overlay (After Effects compatible). Linear or radial gradient between two colors.",
  "author": "D-Ogi",
  "category": "Generate",
  "status": "implemented",
  "shader": "//!PARAM ramp_shape\n//!DESC Ramp Shape (1=Linear, 2=Radial)\n//!TYPE DYNAMIC float\n//!MINIMUM 1.0\n//!MAXIMUM 2.0\n1.0\n\n//!PARAM start_x\n//!DESC Start of Ramp X\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 1.0\n0.5\n\n//!PARAM start_y\n//!DESC Start of Ramp Y\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 1.0\n0.0\n\n//!PARAM end_x\n//!DESC End of Ramp X\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 1.0\n0.5\n\n//!PARAM end_y\n//!DESC End of Ramp Y\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 1.0\n1.0\n\n//!PARAM start_r\n//!DESC Start Color Red\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n0.0\n\n//!PARAM start_g\n//!DESC Start Color Green\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n0.0\n\n//!PARAM start_b\n//!DESC Start Color Blue\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n0.0\n\n//!PARAM end_r\n//!DESC End Color Red\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n255.0\n\n//!PARAM end_g\n//!DESC End Color Green\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n255.0\n\n//!PARAM end_b\n//!DESC End Color Blue\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 255.0\n255.0\n\n//!PARAM blend\n//!DESC Blend With Original\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 100.0\n0.0\n\n//!PARAM scatter\n//!DESC Ramp Scatter\n//!TYPE DYNAMIC float\n//!MINIMUM 0.0\n//!MAXIMUM 450.0\n0.0\n\n//!HOOK MAIN\n//!BIND HOOKED\n//!DESC AE Ramp (Gradient)\n\nfloat hash(vec2 p) {\n    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);\n}\n\nvec4 hook() {\n    vec2 pos = HOOKED_pos;\n    vec2 start = vec2(start_x, start_y);\n    vec2 end_pt = vec2(end_x, end_y);\n\n    float t;\n    if (ramp_shape < 1.5) {\n        // Linear ramp\n        vec2 dir = end_pt - start;\n        float len2 = dot(dir, dir);\n        t = (len2 > 0.000001) ? dot(pos - start, dir) / len2 : 0.0;\n    } else {\n        // Radial ramp\n        float d = distance(pos, start);\n        float maxD = distance(end_pt, start);\n        t = (maxD > 0.0001) ? d / maxD : 0.0;\n    }\n    t = clamp(t, 0.0, 1.0);\n\n    // Scatter (dithering)\n    if (scatter > 0.001) {\n        float noise = (hash(pos * 1000.0) - 0.5) * scatter / 450.0;\n        t = clamp(t + noise, 0.0, 1.0);\n    }\n\n    vec3 sc = vec3(start_r, start_g, start_b) / 255.0;\n    vec3 ec = vec3(end_r, end_g, end_b) / 255.0;\n    vec3 ramp = mix(sc, ec, t);\n\n    vec4 base = HOOKED_texOff(vec2(0.0));\n    float b = blend / 100.0;\n    base.rgb = mix(ramp, base.rgb, b);\n    return base;\n}\n",
  "params": [
    {
      "name": "ramp_shape",
      "displayName": "Ramp Shape",
      "type": "list",
      "default": "1",
      "paramlist": "1;2",
      "paramlistdisplay": "Linear Ramp,Radial Ramp"
    },
    {
      "name": "start_x",
      "displayName": "Start X",
      "type": "animated",
      "min": 0, "max": 1,
      "default": 0.5,
      "decimals": 3,
      "suffix": ""
    },
    {
      "name": "start_y",
      "displayName": "Start Y",
      "type": "animated",
      "min": 0, "max": 1,
      "default": 0.0,
      "decimals": 3,
      "suffix": ""
    },
    {
      "name": "end_x",
      "displayName": "End X",
      "type": "animated",
      "min": 0, "max": 1,
      "default": 0.5,
      "decimals": 3,
      "suffix": ""
    },
    {
      "name": "end_y",
      "displayName": "End Y",
      "type": "animated",
      "min": 0, "max": 1,
      "default": 1.0,
      "decimals": 3,
      "suffix": ""
    },
    {
      "name": "start_r",
      "displayName": "Start Color Red",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 0,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "start_g",
      "displayName": "Start Color Green",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 0,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "start_b",
      "displayName": "Start Color Blue",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 0,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "end_r",
      "displayName": "End Color Red",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 255,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "end_g",
      "displayName": "End Color Green",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 255,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "end_b",
      "displayName": "End Color Blue",
      "type": "animated",
      "min": 0, "max": 255,
      "default": 255,
      "decimals": 0,
      "suffix": ""
    },
    {
      "name": "blend",
      "displayName": "Blend With Original",
      "type": "animated",
      "min": 0, "max": 100,
      "default": 0,
      "decimals": 1,
      "suffix": "%"
    },
    {
      "name": "scatter",
      "displayName": "Ramp Scatter",
      "type": "animated",
      "min": 0, "max": 450,
      "default": 0,
      "decimals": 0,
      "suffix": ""
    }
  ]
}
```

Key patterns demonstrated:
- **List param** (`ramp_shape`): declared as `"type": "list"` in JSON; in the shader, use `float` with threshold comparison (`< 1.5`).
- **Position params** (`start_x`, `start_y`, etc.): normalized [0, 1] range mapping to UV space.
- **Color params** (`start_r`, `start_g`, etc.): AE uses [0, 255]; divide by 255.0 in the shader.
- **Percentage param** (`blend`): AE uses [0, 100]; divide by 100.0 in the shader.
- **Utility function** (`hash`): defined after `//!HOOK` block, before `hook()`.
- **Conditional code paths**: linear vs. radial ramp selected by threshold comparison on `ramp_shape`.

## 6. Common Pitfalls

### Shader format errors

| Mistake | Correct |
|---------|---------|
| `//!PARAM float name` (mpv format) | `//!PARAM name` then `//!TYPE DYNAMIC float` |
| `//!HOOK MAIN` before `//!PARAM` blocks | All `//!PARAM` blocks must come before `//!HOOK MAIN` |
| `//!TYPE int` or `//!TYPE DYNAMIC int` | Use `//!TYPE DYNAMIC float` (int not supported by parser) |
| Missing default value line after MINIMUM/MAXIMUM | Always include a bare number on its own line |
| Using `== 2.0` for float enum comparison | Use threshold: `> 1.5` or `< 1.5` |

### JSON encoding

- The `"shader"` field must be a single JSON string with `\n` for newlines. No actual line breaks inside the string value.
- Backslashes in GLSL (rare) must be escaped as `\\`.

### AE unit conventions

- **Colors**: AE uses 0-255 integer range. Divide by `255.0` in the shader to get [0, 1].
- **Percentages**: AE uses 0-100. Divide by `100.0` in the shader.
- **Positions**: AE uses pixel coordinates, but our shaders use normalized UV [0, 1]. The JSON `min`/`max` should reflect the shader's range, not AE's pixel range.

### Parameter name matching

The `name` field in each JSON param object must exactly match the variable name used in the shader code. The loader passes the value to the shader as `shader_param.<name>`.

## 7. Matching AE Parameters

Use the `ae_lookup.py` tool to discover After Effects parameter names, types, and ranges before writing a new JSON effect:

```bash
# Look up all parameters for a specific AE effect
python filtry_ae/ae_lookup.py "ADBE Ramp"

# List all effects that already have JSON implementations
python filtry_ae/ae_lookup.py --implemented

# Search by partial name
python filtry_ae/ae_lookup.py "Gaussian"
```

The `matchName` field in your JSON must correspond to the AE internal effect name returned by this tool, so that the AEP import mapper can match imported After Effects projects to the correct shader effect.
