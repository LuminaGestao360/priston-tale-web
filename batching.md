# Fewer, bigger draws, and nothing the GPU makes the game wait for (Safari)

Made for phones. On an iPhone 14 Pro Max the game showed 10 to 16 pictures a second at the lowest
graphics level, with the same picture that a cheap PC draws at 60.

## What was slow

Safari runs WebGL on Metal (ANGLE's Metal backend). Two things the old code did are cheap in
Chrome on Windows and very expensive there. This comes from reading ANGLE's source
(`BufferMtl.mm`, `mtl_resources.mm`), not from a profiler on the phone:

- **`glBufferSubData` into a buffer the GPU is using.** The device wrote each draw's vertices
  into one 4 MB ring (fpsfix.md). ANGLE cannot write there while the GPU reads it, so it takes a
  new 4 MB buffer and copies the rest of the old one over
  (`putDataInNewBufferAndStartUsingNewBuffer`). About 150 draws a frame in Ricarten: some 600 MB
  copied for every picture.
- **`glTexSubImage2D` into a texture the GPU is using.** Every piece of text the game writes on
  the picture went through one overlay texture. ANGLE sends what is pending and waits until the
  GPU has finished it (`Texture::replaceRegion`, `ensureResourceReadyForCPU`): the game stood
  still once per text, every frame.

Neither depends on the picture's size, which is why the lower graphics levels did not help.

## What it does now (web only, `m_bBatch`)

- **Draws are kept, then sent together** (`Queue`, `Flush` in `ptgfx_device.cpp`). A draw keeps
  its state (`PtDrawState`) and vertices; strips and fans become triangle lists. It joins an
  earlier draw of the same state when no draw in between would change the result: both are solid
  (depth test decides), both only add light, or they do not touch on the screen. `Flush` puts all
  vertices in a buffer of new storage with one `glBufferData`.
- **`PtGfx_Flush()` must be called before anything else that uses GL**: another render target, a
  clear, a 2D quad, reading back, changing or deleting a texture, the shadow, weather and aura
  passes, Present. New GL code outside the device needs it first.
- **Text pieces take a rested texture** (`TakeTextTexture` in `ptgfx_surface.cpp`): a small pool
  of textures, each left alone for 4 frames after its use.
- **A surface whose pixels changed gets a new texture**, not new pixels in the old one.
- On a phone (`window.ptMobile`) a page without the keyboard focus is no longer held at 30
  pictures a second.

`?nobatch` in the page's address draws one by one as before, to compare. Windows always does.

