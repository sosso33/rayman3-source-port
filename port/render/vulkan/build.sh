# port/render/vulkan/build.sh — lu par tools/native/build.sh quand R3_RENDER=vulkan (variables ROOT, O).
# Nuanceurs GLSL compilés en SPIR-V (glslc) dans $O/gen, inclus par r3_render_vulkan.c ; en-têtes et chargeur de
# Vulkan (Homebrew sous macOS : vulkan-headers, vulkan-loader ; MoltenVK trouvé par le chargeur).
# EN: port/render/vulkan/build.sh — read by tools/native/build.sh when R3_RENDER=vulkan (variables ROOT, O).
# GLSL shaders compiled to SPIR-V (glslc) into $O/gen, included by r3_render_vulkan.c; Vulkan headers and
# loader (Homebrew on macOS: vulkan-headers, vulkan-loader; MoltenVK found by the loader).
VK_PREFIX=${VK_PREFIX:-/opt/homebrew/opt}
GLSLC=${GLSLC:-glslc}
mkdir -p "$O/gen"
for s in vert frag; do
    "$GLSLC" -O --target-env=vulkan1.1 -mfmt=num "$ROOT/port/render/vulkan/r3_fixed.$s" \
        -o "$O/gen/r3_fixed_$s.inc" 2>>"$O/compile.log" || fail=$((fail+1))
done
# variante du nuanceur de points sans discard (pipelines dont le test alpha ne peut rien rejeter)
# EN: variant of the pixel shader without discard (pipelines whose alpha test cannot reject anything)
"$GLSLC" -O --target-env=vulkan1.1 -mfmt=num -DR3_NO_DISCARD "$ROOT/port/render/vulkan/r3_fixed.frag" \
    -o "$O/gen/r3_fixed_frag_nodiscard.inc" 2>>"$O/compile.log" || fail=$((fail+1))
RENDER_CFLAGS="-I$VK_PREFIX/vulkan-headers/include -I$O/gen"
RENDER_LIBS="-L$VK_PREFIX/vulkan-loader/lib -lvulkan -Wl,-rpath,$VK_PREFIX/vulkan-loader/lib"
