# Guard uniform artwork

The renderer uses `uniforms.png` directly. CMake embeds it when building the game.
Each active slot from `fitBodies` occupies 192 × 96 pixels in a grid four slots
wide. Slots 3, 16 and 26 are unused. Each slot has three 64 × 96 panels.
The 768 x 864 atlas ends with two rows of paired front and rear waist maps.
Row eight contains slots 4, 9, 14, 20, 22 and 24. Row nine contains slots
0, 1, 2, 10, 27 and 15. Their top left is (-192, 144), with six units per
horizontal texel and four per vertical texel. Keep the slot order in
paint.cpp and gfx_opengl.cpp synchronized.

* Front and back use RGB for fabric. The renderer adds the actor's skin tone
  multiplied by 1.6 times the inverse alpha. Keep ordinary cloth opaque.
  The upper left corner is (-192, 512) in bind coordinates, at six units per texel.
* The final panel packs sleeve folds in red, long garment folds in green and
  leather details in blue. Middle gray is neutral. The renderer multiplies
  each material by twice its sampled channel.
  The limb maps wrap around the cross section and fold at the side seams.
  The sleeve runs from shoulder to elbow and reverses toward the wrist.
  The leg runs from hip to ankle. Keep the ends of each map neutral.

Edit the PNG directly or regenerate it from the authored patterns and strokes.
Regenerating overwrites any direct edits. From this folder, with a C++17
compiler and zlib, run the following commands.

```sh
g++ -O2 -std=c++17 paint.cpp -lz -o paint
./paint
```

The painter runs offline. A normal game build uses the checked-in PNG alone.
