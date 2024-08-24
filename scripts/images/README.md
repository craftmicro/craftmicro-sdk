# Generate a tilemap

This generates a tilemap in the same way as `tilemap_to_h.py`, but in a nice visual editor.

## Installation

1. Install python
2. Install required packages: `pip install pillow sv_ttk`

Note: pillow is an image library, and sv_tkk is a theme for the app

## Usage instructions

1. Launch the script
2. Click **Load image** and load your source image (png)
3. Enter the tile size (width and height)
4. Select the output color format
5. Click **Export tilemap** to generate the tilemap header file

## Troubleshooting

You must have python 3 (or higher) installed.

If double-clicking `tilemap-editor.py` doesn't work, open a terminal to this folder and run `python tilemap-editor.py`.
