import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import sv_ttk
from PIL import ImageTk, Image, ImageDraw
from os import path
import math
import re
from tilemap_to_h import generateHeaderFile

window = tk.Tk()
window.title("Tilemap Editor")
window.geometry("800x400")

# Pixel format codes
pfCodes = {
    "ARGB4444": "aRGB 4444",
    "4444": "aRGB 4444",
    "ARGB6666": "aRGB 6666",
    "6666": "aRGB 6666",
    "ARGB8565": "aRGB 8565",
    "8565": "aRGB 8565",
    "ARGB8888": "aRGB 8888",
    "8888": "aRGB 8888",
    "RGB565": "RGB 565",
    "565": "RGB 565",
    "RGB888": "RGB888",
    "888": "RGB 888",
    "A2": "Grayscale2",
    "A4": "Grayscale4",
    "A8": "Grayscale8"
}

# slugify a string
def slugify(text):
    text = text.lower()
    return re.sub(r'[\W_]+', '_', text)

# Integer validation
def validate(P):
    if str.isdigit(P) or P == "":
        return True
    else:
        return False
vcmd = (window.register(validate),'%P')
image = None
image_scale = 1
image_filename = ""

# Draw pixel grid on image
def drawImageGrid(event=None):
    global image, image_scale, lImage
    bExport.config(state=tk.DISABLED)
    if image is None:
        return
    
    width, height = image.size
    image_scale = max(1, math.floor(min(800/width, 400/height)))
    width *= image_scale
    height *= image_scale
    image_grid = image.copy().resize((width, height), Image.NEAREST)

    # draw grid lines on image
    draw = ImageDraw.Draw(image_grid)
    
    tile_width = int(iTileWidth.get())*image_scale
    tile_height = int(iTileHeight.get())*image_scale
    for x in range(0, width, tile_width):
        draw.line((x, 0, x, height), fill="red")
    for y in range(0, height, tile_height):
        draw.line((0, y, width, y), fill="red")
    photo = ImageTk.PhotoImage(image_grid)
    lImage.config(image=photo)
    lImage.image = photo
    lImage.pack()
    bExport.config(state=tk.NORMAL)

# Load image
def loadImage():
    global image, image_filename
    image_filename = filedialog.askopenfilename(title="Select image file", filetypes=[("Image files", "*.png *.jpg *.bmp")])
    image = Image.open(image_filename)
    fileparts = path.basename(image_filename).split('.')
    for opstr in fileparts:
        if opstr[1] == '-':
            if opstr[0] == 't':
                tilesize = [int(x) for x in opstr[2:].split('x')]
                if len(tilesize)==2:
                    tilewidth, tileheight = tilesize[:2]
                    iTileWidth.delete(0,tk.END)
                    iTileWidth.insert(0, str(tilewidth))
                    iTileHeight.delete(0,tk.END)
                    iTileHeight.insert(0, str(tileheight))
            elif opstr[0] == 'p':
                out_format = opstr[2:]
                export_format.set(pfCodes[out_format])
    drawImageGrid()

def exportTilemap():
    # Check if tile width and height exactly divides image width and height
    width, height = image.size
    tile_width = int(iTileWidth.get())
    tile_height = int(iTileHeight.get())
    if width % tile_width != 0 or height % tile_height != 0:
        if not messagebox.askokcancel(title="Check tile width and height", message="The image does not evenly divide into the specified tile width and height. Do you want to continue?"):
            return
    options = {}
    print('Original filename:', image_filename)
    pixel_format = list(pfCodes.keys())[list(pfCodes.values()).index(export_format.get())]
    options["p"] = pixel_format
    options["t"] = str(tile_width) + "x" + str(tile_height)
    if bTrans['text'] != "Transparency":
        options["a"] = bTrans['text']
    folder_path = path.dirname(image_filename)
    name = slugify(path.basename(image_filename).split('.')[0])
    header = generateHeaderFile(image, name, options)
    outfile = open(folder_path + '/' + name + '.h', 'w')
    outfile.write(header)
    outfile.close()
    print('    Saved to ' + folder_path + '/' + name + '.h')

def selectTransparentColor(event):
    print(event.x, event.y)
    px = math.floor(event.x / image_scale)
    py = math.floor(event.y / image_scale)
    # Get color of pixel of image at (px, py)
    color = image.getpixel((px, py))
    bTrans['text'] = "#{0:02x}{1:02x}{2:02x}".format(color[0], color[1], color[2])

# Build GUI
left_frame = ttk.Frame(window, width=15)
left_frame.grid(row=0, column=0, padx=10, pady=5, sticky="nw")

bLoad = ttk.Button(left_frame, text="Load image", command=loadImage)
bLoad.pack(pady=5, fill="x")
bLoad.padding = 10

lTileWidth = tk.Label(left_frame, text="Tile width (px)", anchor="w")
lTileWidth.pack(fill="x")
iTileWidth = ttk.Entry(left_frame, validate="key", validatecommand=vcmd)
iTileWidth.insert(0, "16")
iTileWidth.bind('<FocusOut>', drawImageGrid)
iTileWidth.pack(pady=5)

lTileHeight = tk.Label(left_frame, text="Tile height (px)", anchor="w")
lTileHeight.pack(fill="x")
iTileHeight = ttk.Entry(left_frame, validate="key", validatecommand=vcmd)
iTileHeight.insert(0, "16")
iTileHeight.bind('<FocusOut>', drawImageGrid)
iTileHeight.pack(pady=5)

lFormat = tk.Label(left_frame, text="Pixel format", anchor="w")
lFormat.pack(fill="x")
export_format = tk.StringVar(left_frame) 
sFormat = ttk.OptionMenu(left_frame, export_format, "RGB 565", "aRGB 8565", "aRGB 8888", "aRGB 6666", "aRGB 4444", "RGB 565", "RGB 888", "Grayscale2", "Grayscale4", "Grayscale8")
sFormat.pack(pady=5, fill="x")

style = ttk.Style()
style.configure("bTrans.TButton", background="#ff00ff")
bTrans = ttk.Button(left_frame, text="Transparency", style="bTrans.TButton")
bTrans.pack(pady=5, fill="x")
bTrans.padding = 10

bExport = ttk.Button(left_frame, text="Export tilemap", command=exportTilemap)
bExport.pack(pady=5, fill="x")
bExport.config(state=tk.DISABLED)

right_frame = ttk.Frame(window)
right_frame.grid(row=0, column=1, padx=10, pady=5, sticky="nw")
window.grid_columnconfigure(1, weight=1)

lImage = tk.Label(right_frame, anchor="nw")
lImage.bind('<Button-1>', selectTransparentColor)

sv_ttk.set_theme("dark")

window.mainloop()
