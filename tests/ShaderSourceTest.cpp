// Shader source tests: annotations (@param, @buffer, @channel) and HLSL compiler messages.
#include <cstdio>
#include <string>

#include "TestUtil.h"
#include "wallpaper/shader/ShaderSource.h"

using lwe::test::Check;

void RunShaderSourceTests() {
    lwe::test::Section("Shaders: annotations");
    {
        const std::string source = R"(// @param float intensity 1.0 0.0 2.0 "Intensity"
// @param color tone 0.2 0.5 1.0 "Color"
// @param bool bars true
// @param float speed 1.0          <- reserved
// @param vec3 foo 1 2 3            <- unknown type
// @parameter float ignore 1.0
)";
        std::vector<std::string> warnings;
        const auto params = lwe::ParseShaderParams(source, warnings);
        Check(params.size() == 3 && params[0].desc.label == "Intensity" && params[0].desc.maxValue == 2.0f &&
                  params[1].desc.kind == lwe::ParamKind::Color && params[2].slot == 2 && warnings.size() == 2,
              "@param: float / color / bool, reserved name and unknown type reported, @parameter ignored");
    }
    {
        const std::string source = R"(
// @buffer A
// @buffer B half
// @channel A 0 A
// @channel A 1 audio
// @channel B 0 buffer A
// @channel image 0 B
// @channel image 1 image textures/noise.png clamp
// @channel image 2 keyboard
)";
        std::vector<std::string> warnings;
        const lwe::ShaderLayout layout = lwe::ParseShaderLayout(source, warnings);
        const auto& a = layout.buffers[0];
        const auto& b = layout.buffers[1];
        const auto& image = layout.image;
        Check(a.enabled && b.enabled && !layout.buffers[2].enabled && b.scale == 0.5f && layout.MultiPass() &&
                  a.channels[0].kind == lwe::ChannelKind::Buffer && a.channels[0].buffer == 0 &&
                  a.channels[1].kind == lwe::ChannelKind::Audio && b.channels[0].buffer == 0 &&
                  image.channels[0].buffer == 1 && image.channels[1].kind == lwe::ChannelKind::Image &&
                  image.channels[1].image == "textures/noise.png" && !image.channels[1].repeat &&
                  image.channels[2].kind == lwe::ChannelKind::Keyboard && warnings.empty(),
              "@buffer / @channel: buffers, half resolution, feedback, audio, clamped image, keyboard");
    }
    {
        std::vector<std::string> warnings;
        const lwe::ShaderLayout layout = lwe::ParseShaderLayout(R"(
// @channel image 0 C
// @channel image 7 audio
// @buffer E
// @channel image 1 webcam
)",
                                                                warnings);
        Check(!layout.MultiPass() && warnings.size() == 4, "undeclared buffer, channel 7, pass E, unknown source: reported");
        std::vector<std::string> none;
        Check(!lwe::ParseShaderLayout("void mainImage(out float4 c, in float2 p) {}", none).UsesChannels() && none.empty(),
              "simple shader: a single pass, no channel");
    }

    lwe::test::Section("Shaders: compiler messages");
    {
        const std::string diagnostics =
            "C:\\Wallpapers\\My Shader.hlsl(12,5-9): error X3004: undeclared identifier 'foo'\n"
            "C:\\Wallpapers\\My Shader.hlsl(3,1): warning X3206: implicit truncation of vector type\n"
            "lwe_epilogue(4,5): error X3013: 'mainImage': no matching 1 parameter function\n"
            "error without position\n";
        const auto messages = lwe::ParseCompileMessages(diagnostics, "C:/Wallpapers/My Shader.hlsl");
        Check(messages.size() == 4 && messages[0].line == 12 && messages[0].column == 5 && messages[0].error &&
                  messages[0].text == "undeclared identifier 'foo' (X3004)" && messages[1].line == 3 &&
                  !messages[1].error && messages[2].line == 0 && messages[2].error && messages[3].line == 0,
              "file line and column, warning, epilogue and message without position");
    }
    {
        const std::string text = lwe::NewShaderTemplate("My wallpaper");
        std::vector<std::string> warnings;
        Check(text.find("// @title My wallpaper") != std::string::npos && lwe::ParseShaderParams(text, warnings).size() == 4 &&
                  warnings.empty() && text.find("void mainImage") != std::string::npos,
              "\"New shader\" template: title, 4 valid settings, mainImage");
    }
}
