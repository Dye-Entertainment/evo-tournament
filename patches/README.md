# Engine patches

Fixes for the pinned `evogine` revision. CMake applies each `*.patch` to the
submodule at configure time (skipping ones already applied), so a fresh clone
builds without manual steps. Remove a patch once the fix lands upstream and the
submodule is bumped.

Current patches:

- `0001-gltf-skinned-models-without-clips.patch`: the glTF reader keeps a skin's
  joints and inverse bind matrices even when the file has no animation clips (the
  animator system skips such animators); the mesh loader lays out vertex
  attributes in a fixed order (position, normal, UV, bone ids, weights, tangent)
  instead of the order the file lists them, so shader locations line up; the
  `Name` component holds 32 characters and the reader truncates longer node
  names instead of overflowing it. Used by the character models in
  `resources/characters`.
