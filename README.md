# ASCII animation

A browser based ASCII animation rendered by a C++17 triangle rasterizer compiled to WebAssembly. The reusable engine handles perspective projection, directional lighting, a depth buffer, character shading, and color. Its scenes follow a procedural butterfly, betta fish and school, and a blooming rose.

## Local run

Put the test track at `~/Downloads/weird-fishes.mp3`, then run:

```sh
npm install
npm run engine:wasm
npm run dev
```

The Vite development server reads the MP3 from Downloads and serves it through a local-only route. The audio file stays outside the project, is not copied into `public/` or `dist/`, and is excluded from Git. If the file is missing, the screen offers Retry after initialization fails.

## Build

```sh
npm run engine:native
npm run engine:wasm
npm run build
```

`engine/include/choreography.hpp` holds all cue timings in seconds on the decoded audio playback clock. The MP3 stays local and is never bundled into builds.

GitHub Actions runs the native WebAssembly and frontend production builds on pushes to `main` and pull requests. The workflow does not publish the site.

The supplied track was checked locally with `ffprobe` and an RMS/silence scan. The final sustained silence begins at 313.69 seconds. The fish transformations now begin at 145 seconds; the rose starts forming at 202 seconds, begins blooming at 217 seconds, reaches full bloom at 241 seconds, and reveals the final line at 242 seconds. This gives the rose more than a minute on screen before the final fade. The butterfly-to-fish handoff is placed around the rise near 58 seconds.

## Geometry references

Rendering techniques were reviewed in [auraascii](https://github.com/sunilgentyala/auraascii) (MIT; glyph atlas and edge-aware rendering), [living-ascii](https://github.com/yusen-dev/living-ascii) (MIT; glyph density and strand detail), and [ascii-butterfly](https://github.com/riki-k-dev/ascii-butterfly) (MIT; animated silhouette and responsive density). Fish anatomy and motion were reviewed in [aquascape-3d-aquarium](https://github.com/o1egkl/aquascape-3d-aquarium) (MIT; halfmoon tail and veil fins), [fish-gen](https://github.com/JacobKulberg/fish-gen) (MIT; lofted body spine and continuous swim poses), and [aquarium](https://github.com/jamisonhill/aquarium) (MIT; procedural motion and runtime quality scaling).

No source code, geometry, or assets were copied from these projects. The C++ scenes remain original project geometry; the research informed the supersampled edge-aware cell resolve, cached browser glyph masks, expanded caudal fan, and runtime quality adjustment.
