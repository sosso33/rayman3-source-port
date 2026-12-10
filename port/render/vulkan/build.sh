# port/render/vulkan/build.sh — lu par tools/native/build.sh quand R3_RENDER=vulkan (variables ROOT, O).
# Nuanceurs GLSL compilés en SPIR-V (glslc) dans $O/gen, inclus par r3_render_vulkan.c ; en-têtes et chargeur de
# Vulkan (Homebrew sous macOS : vulkan-headers, vulkan-loader ; MoltenVK trouvé par le chargeur).
VK_PREFIX=${VK_PREFIX:-/opt/homebrew/opt}
GLSLC=${GLSLC:-glslc}
mkdir -p "$O/gen"
for s in vert frag; do
    "$GLSLC" -O --target-env=vulkan1.1 -mfmt=num "$ROOT/port/render/vulkan/r3_fixed.$s" \
        -o "$O/gen/r3_fixed_$s.inc" 2>>"$O/compile.log" || fail=$((fail+1))
done
RENDER_CFLAGS="-I$VK_PREFIX/vulkan-headers/include -I$O/gen"
RENDER_LIBS="-L$VK_PREFIX/vulkan-loader/lib -lvulkan -Wl,-rpath,$VK_PREFIX/vulkan-loader/lib"
