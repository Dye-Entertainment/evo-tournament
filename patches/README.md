# Engine patches

Fixes for the pinned `evogine` revision. CMake applies each `*.patch` to the
submodule at configure time (skipping ones already applied), so a fresh clone
builds without manual steps. Remove a patch once the fix lands upstream and the
submodule is bumped.

Current patches:

- `0001-gltf-skinned-models-without-clips.patch`: the glTF reader keeps a skin's
  joints and inverse bind matrices even when the file has no animation clips (the
  animator system skips animators without a clip); the mesh loader lays out vertex
  attributes in a fixed order (position, normal, UV, bone ids, weights, tangent)
  instead of the order the file lists them, so shader locations line up; the
  reader truncates node names longer than the `Name` component instead of
  overflowing it. Used by the character models in `resources/characters`.
- `0002-evogen-check-meshes-include.patch`: `evogen`'s `checkmeshes` command
  includes the glTF mesh validation header by its full `fastgltf/` path; without
  it evogen does not compile. `make evogen` applies the patches before building
  evogen, since evogen is configured separately from the game.
- `0003-rmlui-font-engine-multiline-text.patch`: the RmlUi font engine adds each
  line's glyphs to the meshes RmlUi passes in instead of clearing them, so text
  that wraps onto several lines shows every line, not just the last one.
