#pragma once

// Rewrites /tmp/zaparoo_main once the video settings are known, before the
// frontend starts. 540p for HD CRTs needs the scaler, which direct video skips.
void zaparoo_publish_video_capabilities(bool direct_video);
