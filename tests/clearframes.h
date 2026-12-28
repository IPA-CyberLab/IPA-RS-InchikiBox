// Unit fixtures reset the whole client state between cases without
// allocating additional banks or invalidating their bound pointers.
static void clear_frames(void) {
    memset(frames->painted, 0, frames->pixel_bytes);
    memset(frames, 0, __builtin_offsetof(Framebuffer, painted));
}
