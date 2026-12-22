package local.ns3.expansion;

/**
 * FPS-independent sprite animation player supporting loop, one-shot,
 * transitionRules, hitFrame and effectFrame queries without allocations.
 */
public final class SpriteAnimator {
    private AnimationRegistry.AnimClip clip;
    private float timer = 0f;
    private int frame = 0;
    private boolean finished = false;
    private int lastEffectFrame = -1;

    public void play(AnimationRegistry.AnimClip nextClip, boolean forceRestart) {
        if (nextClip == null) return;
        if (!forceRestart && clip == nextClip) return;
        clip = nextClip;
        timer = 0f;
        frame = 0;
        finished = false;
        lastEffectFrame = -1;
    }

    public void update(float dt) {
        if (clip == null || finished) return;
        timer += dt;
        float dur = clip.frameDuration;
        while (timer >= dur) {
            timer -= dur;
            frame++;
            if (frame >= clip.frameCount) {
                if (clip.loop) {
                    frame = 0;
                    lastEffectFrame = -1;
                } else {
                    frame = clip.frameCount - 1;
                    finished = true;
                    break;
                }
            }
        }
    }

    public AnimationRegistry.AnimClip getClip() { return clip; }
    public int getFrame() { return frame; }
    public boolean isFinished() { return finished; }

    public boolean consumeEffectFrame() {
        if (clip == null || clip.effectFrame < 0) return false;
        if (frame == clip.effectFrame && lastEffectFrame != frame) {
            lastEffectFrame = frame;
            return true;
        }
        return false;
    }
}
