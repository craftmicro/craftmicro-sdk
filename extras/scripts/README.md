# Scripts

Various python scripts are provided to help build the resources
you might need in your Craft Micro project.

## Build all resources

The simplest way to do this is to place all your resources into
the `resources` folder (back one from this folder) and then run
`build_resources.py` from the `extras/scripts` folder.

It will step through each file in the resources and convert them
to header files. The following files are processed:

- .xm (XM music modules)
- .bdf (BDF pixel font files)
- .png/bmp/jpg (Pixmaps: images and tile sheets)
- .svg (Shapes: vector drawings, [read more](vector/README.md). Nothing in the
  SDK draws them yet)

Tile maps are not converted by `build_resources.py`. Convert each one
with `maps/tilemap_to_h.py` ([read more](maps/README.md)).

Layered sprites are not converted by it either. `images/layered_sprite_to_h.py`
makes one from tiles of an image and a JSON description; the comment at the
top of the script describes the JSON file. The Aseprite script
`aseprite/layered-sprite.lua` exports one from a drawing.

You can specify options in the filename of the resources. Be sure
to check out the readme files in each of the sub-folders here to
see which options are available for `audio`, `fonts`, `images` and `vector`.

## Editors

You can also process the resources by running the editors one by
one. These are apps that you can use to build resources if you'd
rather not deal with scripts.

The following editors are available:

### Pixmap editor

Use this to generate pixmaps from images. This takes a source
image and lets you specify how to slice it up into tiles, and
then export it as a pixmap header file. 

[Read more about the Pixmap editor](images/README.md)
