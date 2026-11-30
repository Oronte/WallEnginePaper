// Tests de la phase 6 : annotations des shaders (@param, @buffer, @channel) et messages du compilateur HLSL.
#include <cstdio>
#include <string>

#include "TestUtil.h"
#include "wallpaper/shader/ShaderSource.h"

using lwe::test::Check;

void RunShaderSourceTests() {
    lwe::test::Section("Shaders : annotations");
    {
        const std::string source = R"(// @param float intensity 1.0 0.0 2.0 "Intensité"
// @param color teinte 0.2 0.5 1.0 "Couleur"
// @param bool barres true
// @param float speed 1.0          <- reserve
// @param vec3 foo 1 2 3            <- type inconnu
// @parameter float ignore 1.0
)";
        std::vector<std::string> warnings;
        const auto params = lwe::ParseShaderParams(source, warnings);
        Check(params.size() == 3 && params[0].desc.label == "Intensité" && params[0].desc.maxValue == 2.0f &&
                  params[1].desc.kind == lwe::ParamKind::Color && params[2].slot == 2 && warnings.size() == 2,
              "@param : float / color / bool, nom reserve et type inconnu signales, @parameter ignore");
    }
    {
        const std::string source = R"(
// @buffer A
// @buffer B half
// @channel A 0 A
// @channel A 1 audio
// @channel B 0 buffer A
// @channel image 0 B
// @channel image 1 image textures/bruit.png clamp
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
                  image.channels[1].image == "textures/bruit.png" && !image.channels[1].repeat &&
                  image.channels[2].kind == lwe::ChannelKind::Keyboard && warnings.empty(),
              "@buffer / @channel : buffers, demi-resolution, feedback, audio, image bornee, clavier");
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
        Check(!layout.MultiPass() && warnings.size() == 4, "buffer non declare, canal 7, passe E, source inconnue : signales");
        std::vector<std::string> none;
        Check(!lwe::ParseShaderLayout("void mainImage(out float4 c, in float2 p) {}", none).UsesChannels() && none.empty(),
              "shader simple : une seule passe, aucun canal");
    }

    lwe::test::Section("Shaders : messages du compilateur");
    {
        const std::string diagnostics =
            "C:\\Fonds\\Mon Shader.hlsl(12,5-9): error X3004: undeclared identifier 'foo'\n"
            "C:\\Fonds\\Mon Shader.hlsl(3,1): warning X3206: implicit truncation of vector type\n"
            "lwe_epilogue(4,5): error X3013: 'mainImage': no matching 1 parameter function\n"
            "erreur sans position\n";
        const auto messages = lwe::ParseCompileMessages(diagnostics, "C:/Fonds/Mon Shader.hlsl");
        Check(messages.size() == 4 && messages[0].line == 12 && messages[0].column == 5 && messages[0].error &&
                  messages[0].text == "undeclared identifier 'foo' (X3004)" && messages[1].line == 3 &&
                  !messages[1].error && messages[2].line == 0 && messages[2].error && messages[3].line == 0,
              "ligne et colonne du fichier, avertissement, epilogue et message sans position");
    }
    {
        const std::string text = lwe::NewShaderTemplate("Mon fond");
        std::vector<std::string> warnings;
        Check(text.find("// @title Mon fond") != std::string::npos && lwe::ParseShaderParams(text, warnings).size() == 4 &&
                  warnings.empty() && text.find("void mainImage") != std::string::npos,
              "modele « Nouveau shader » : titre, 4 reglages valides, mainImage");
    }
}
