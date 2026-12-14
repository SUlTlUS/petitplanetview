# Linux offline tests use a surfaceless EGL display and Mesa or a hardware GLES driver.
# Install libegl-dev, libgles-dev and libgl1-mesa-dri on Debian.
export EGL_PLATFORM="${EGL_PLATFORM:-surfaceless}"
export LP_NUM_THREADS="${LP_NUM_THREADS:-2}"
if [[ -n "${TOOLS:-}" && -f "$TOOLS/gles/usr/lib/x86_64-linux-gnu/libGLESv2.so.2" ]]; then
    export LD_LIBRARY_PATH="$TOOLS/gles/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
