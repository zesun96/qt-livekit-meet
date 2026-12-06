# Application icon

The mint camera and speech-bubble mark uses the meeting UI palette. The rounded
navy tile has transparent outer corners.

- `app-icon.png`: original generated image, embedded as the Qt application/window icon.
- `app-icon.ico`: Windows executable icon with 16, 20, 24, 32, 40, 48, 64, 128,
  and 256 pixel frames, resized from the PNG with Windows System.Drawing.
- `app.rc.in`: Windows resource template configured by CMake with an absolute icon path.

Created using the built-in `image_gen` tool. Generation prompt:

> Use case: logo-brand. Asset type: Windows desktop app icon for Qt LiveKit Meet, a video meeting app. Create one original, polished, minimal icon: a bold mint-green symbol combining a video camera silhouette with a small conversational speech-bubble tail, centered on a dark navy rounded-square tile. The camera body has a generous simple dark negative-space window; the right camera wedge and lower-left speech tail are clear, chunky geometric forms. Flat vector-like geometry, clean curves, optical balance, two colors only: mint #72D6BA and navy #18212A. Square 1024x1024 composition; the dark rounded-square tile fills about 94% of the canvas, with genuinely transparent pixels outside its rounded corners. The mint emblem fills about 65% of the tile and must remain unmistakable at 16px and 32px. No text, letters, wordmark, tiny details, gradients, shadows, glows, 3D, mockups, border, watermark, or existing brand logos. Deliver the single finished app icon, not a presentation sheet.
