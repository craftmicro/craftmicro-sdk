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
- .png/bmp/jpg (Tile maps)

You can specify options in the filename of the resources. Be sure
to check out the readme files in each of the sub-folders here to
see which options are available for `audio`, `fonts` and `images`.

## Editors

You can also process the resources by running the editors one by
one. These are apps that you can use to build resources if you'd
rather not deal with scripts.

The following editors are available:

### Tilemap editor

Use this to generate tilemaps from images. This takes a source
images and lets you specify how to slice it up into tiles, and
then export it as a tilemap header file. 

[Read more about the Tilemap editor](images/README.md)
