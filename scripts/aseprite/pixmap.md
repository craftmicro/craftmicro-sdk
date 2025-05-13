# Pixmap

A Pixmap is an uncompressed bitmap format used by Craft Micro. It contains
pixel data and palette data (for indexed images), and can optionally contain
tiles like a sprite sheet.

A large number of color formats are supported. Some color formats use fewer
bytes, but result in fewer colors being possible.

## To add the script to Aseprite

- Open Aseprite
- Go to `File > Scripts > Open scripts folder`
- Copy `pixmap.lua` to the folder
- Go to `File > Scripts > Rescan scripts folder`
- The script is now available. To run it, go to `File > Scripts > pixmap`

## To draw and use a Pixmap

- Run the script and select the export options
- Click 'save pixmap'
- The pixmap header file will be generated in the same folder as the aseprite file

## To load a pixmap

You can also load a pixmap from a .h header file.
**Warning:** The entire aseprite file and palette will be replaced by the loaded pixmap.

- Run the script and click 'load pixmap'
