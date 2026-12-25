# Generate a pixmap

`pixmap_editor.py` generates a pixmap header (`craft::PixmapData`, drawn by `Sprite`) in the same way as `pixmap_to_h.py`, but in a nice visual editor.

## Installation

1. Install python
2. Install required packages: `pip install pillow sv_ttk`

Note: pillow is an image library, and sv_tkk is a theme for the app

## Usage instructions

1. Launch the script
2. Click **Load image** and load your source image (png)
3. Enter the tile size (width and height)
4. Select the output color format
5. Click **Export pixmap** to generate the pixmap header file

## Troubleshooting

You must have python 3 (or higher) installed.

If double-clicking `pixmap_editor.py` doesn't work, open a terminal to this folder and run `python pixmap_editor.py`.
