# Changelog

## 0.2.1 - Foundation fixes

- Fixed opacity edits so they update the active in-memory preset.
- Preset selection now synchronizes both Size and Opacity controls without
  firing change handlers while controls are being populated.
- Mouse handlers now ignore synthesized mouse events, reducing the risk of a
  tablet stroke being processed twice by Qt/OS input translation.
- Added the documented `resources/brushforms` and `resources/textures`
  directories so the post-build resource-copy step has valid source folders.
- Added a `.gitignore` for build products and local IDE files.

This release is still an early prototype. Compilation and hardware tablet
behavior must be verified on the target Windows/Qt installation.
