from glob import glob
from os import path
import sys
from PIL import Image
import re

###
### Compile resources to c header files
###

# There are three ways that this script can be called:
# 1. Directly from the command line with no arguments. In this case, the
#    script will step through all image files in the resources folder and
#    prepare a header file for each so that the pixmap is compiled into the
#    program.
# 2. From the command line with the path of one image, and optionally the
#    path of the header file to write:
#        python3 pixmap_to_h.py tiles.t-16x16.p-ARGB8888.i-auto.png tiles.h
#    Without the second path, the header is written next to the image.
# 3. As a function from another script. In this case, the caller
#    should call generateHeaderFile to process a single image, or
#    processImageFilesFromFolder to process all images in a folder.

###
### processImageFilesFromFolder(path)
###

# The script will load all valid images from the specified folder. The
# filename will determine the options used to convert the image to a
# pixmap. Any image called 'preview' will be ignored.

# The filename will determine the header file name and variable name.
# Optional parameters may be included in the filename of the resource.

#		.bmp
#		.png
#		.jpg
#		.jpeg
#
#		Options:
#			Add these options as part of the file name of the source image:
#		
#				t-__x__
#						will process the image as individual tiles.
#						instead of all pixels top to bottom, the array will
#						contain the pixels of the first tile, followed by the
#						second etc. Examples:
#						t-32x32		(tileset.t-32x32.bmp)
#						t-8x16		(character_sprites.t-8x16.png)
#				p-___
#						Specify the pixel format. Note: If a format with alpha is specified and the
#						source image does not contain an alpha channel, all alpha values will be 1.0
#						p-RGB565		p-565		Default. 16-bit packed format. 	RRRRRGGGGGGBBBBB
#						p-ARGB4444		p-4444		16-bit packed with alpha.		aaaaRRRRGGGGBBBB
#						p-ARGB8565		p-8565		24-bit packed with alpha.		aaaaaaaaRRRRRGGGGGGBBBBB
#						p-ARGB6666		p-6666		24-bit packed with alpha.		aaaaaaRRRRRRGGGGGGBBBBBB
#						p-RGB888		p-888		24-bit, no alpha				RRRRRRRRGGGGGGGGBBBBBBBB
#						p-ARGB8888		p-8888		32-bit, with alpha				aaaaaaaaRRRRRRRRGGGGGGGGBBBBBBBB
#						p-A#			These formats take a grayscale image (color is converted to grayscale) and converted to an alpha map
#						p-A2						2-bit alpha only (0,1,2,3)		aa (packed)
#						p-A4						4-bit alpha only (0-15)			aaaa (packed)
#						p-A8						8-bit alpha only (0-255)		aaaaaaaa
#						
#						Examples:
#						character_sprites.t-8x16.p-565.png
#						gui_icons.t-24x24.p-ARGB8888.png
#						
#				i-auto
#						Store the pixels as indexes into a palette (an indexed pixmap). The palette
#						holds each different color of the image once, in the pixel format given by
#						p-___, and each pixel is stored in the smallest number of bits that can hold
#						an index (1 to 8). Use this for images with few colors: it makes the data
#						much smaller. The image can have at most 256 different colors after it is
#						converted to the pixel format. With more, the option is ignored. Not
#						available for the p-A# formats.
#						Example:
#						tiles.t-16x16.p-ARGB8888.i-auto.png
#
#				a-___
#						If the pixel format does not support an alpha channel, specify a color to be
#						treated as a fully transparent color (for on/off alpha). This can be specified as
#						any of the following:
#						a-FF00FF		A hexadecimal color value that matches the pixel format. Do NOT
#										start with 0x		
#						a-10x12			NOT YET SUPPORTED: The coordinates of a pixel within the image. The color
#										of that pixel will be used as the transparent color. Most often
#										this is 0x0 (top-left).
#									

###
### generateHeaderFile(im, name, options):
###

# The script will process a single Image object and return a string that can be
# saved as a header file. The name will be used as the variable name in the header
# file. The options will determine how the image is processed.

# The options are the same as for processImageFilesFromFolder, except that they are
# passed as a dictionary.
# For example, to process an image as a tileset with 16x16 tiles in RGB565 format:
#		out = generateHeaderFile(im, 'tileset', {'t':'16x16','p':'RGB565'})

###
### Code starts here
###

# Define some pixel formatting functions
# 565 as two 8-bit unsigned int
def pixel565( a, r, g, b ):
	# first place in single 16-bit number, then split
	p = int((r << 8) & 0b1111100000000000) | int((g << 3) & 0b0000011111100000) | int((b >> 3) & 0b0000000000011111)
	return [(p>>8),p&255]

# 888 as three 8-bit unsigned ints
def pixel888( a, r, g, b ):
	return [int(r), int(g), int(b)]

# 4444 as two 8-bit unsigned int
def pixel4444( a, r, g, b ):
	# first place in single 16-bit number, then split
	p = int((a << 8) & 0b1111000000000000) | int((r << 4) & 0b0000111100000000) | int(g & 0b0000000011110000) | int((b >> 4) & 0b0000000000001111)
	return [(p>>8),p&255]

# 6666 as three 8-bit unsigned ints
def pixel6666( a, r, g, b ):
	# first place in single 24-bit number, then split
	p = int((a << 16) & 0b111111000000000000000000) | int((r << 10) & 0b000000111111000000000000) | int((g<<4) & 0b000000000000111111000000) | int((b >> 2) & 0b000000000000000000111111)
	return [int((p>>16) & 255),int((p>>8) & 255),int(p & 255)]

# 8565 as three 8-bit unsigned ints
def pixel8565( a, r, g, b ):
	# first place in single 24-bit number, then split
	p = int((a << 16) & 0b111111110000000000000000) | int((r << 8) & 0b000000001111100000000000) | int((g<<3) & 0b000000000000011111100000) | int((b >> 3) & 0b000000000000000000011111)
	return [int((p>>16) & 255),int((p>>8) & 255),int(p & 255)]

# 8888 as four 8-bit unsigned ints 
def pixel8888( a, r, g, b ):
	return [int(a), int(r), int(g), int(b)]

# 8888 as a single 2-bit mask value (0 - 3)
def pixel2( a, r, g, b ):
	p = round( (r + g + b) / 255 )
	return [p]

# 8888 as a single 4-bit mask value (0 - 15)
def pixel4( a, r, g, b ):
	p = round( (r + g + b) / 51 )
	return [p]

# 8888 as a single 8-bit mask value (0 - 255)
def pixel8( a, r, g, b ):
	p = round( (r + g + b) / 3 )
	return [p]

# Pixel transformations
convertPixelFuncs = {
    'RGB565': pixel565,
    'RGB888': pixel888,
    'ARGB4444': pixel4444,
    'ARGB6666': pixel6666,
    'ARGB8565': pixel8565,
    'ARGB8888': pixel8888,
	'A2': pixel2,
	'A4': pixel4,
	'A8': pixel8
}

# slugify a string
def slugify(text):
    text = text.lower()
    return re.sub(r'[\W_]+', '_', text)

# Process image files in the resources folder
def processImageFilesFromFolder(folder_path):
	resources = glob('*.png', root_dir=folder_path)
	resources.extend(glob('*.bmp', root_dir=folder_path))
	resources.extend(glob('*.jpg', root_dir=folder_path))
	resources.extend(glob('*.jpeg', root_dir=folder_path))
	for file in list(resources):
		processImageFile(folder_path + '/' + file)

# Process one image file. The options are read from the file name. If no
# output path is given, the header is saved next to the image
def processImageFile(image_path, output_path = None):
	# Split the filename by dot to get the parts, including options
	filename = path.basename(image_path)
	fileparts = filename.split('.')
	if len(fileparts) < 2:
		return

	# first and last parts of filename are name and extn
	name = slugify(fileparts.pop(0))
	extn = fileparts.pop().lower()

	# ignore previews
	if name == 'preview': return

	# any remaining parts are options
	options = {}
	for opstr in fileparts:
		options[opstr[:1]] = opstr[2:]

	### IMAGES
	if extn in ['png','bmp','jpg','jpeg']:
		# load the image
		im = Image.open(image_path)

		# Create the header file
		outstr = generateHeaderFile(im, name, options)

		# Save
		if output_path is None:
			output_path = path.join(path.dirname(image_path), name + '.h')
		outfile = open(output_path, 'w')
		outfile.write(outstr)
		outfile.close()
		print('  Saved as '+output_path)

# Generate a header file for an image
def generateHeaderFile(im, name, options):
	# Start the output
	outstr = ''

	# Some useful messages to console
	print()
	print('Processing',name,'(image)')
	print('  Source image mode is',im.mode)

	# Images with a palette, with gray levels or with a transparent color are
	# converted, so that every pixel is read as RGB or RGBA
	if im.mode != 'RGBA' and (im.mode in ('P','PA','LA','La') or 'transparency' in im.info):
		im = im.convert('RGBA')
	elif im.mode not in ('RGB','RGBA'):
		im = im.convert('RGB')

	# Check if the image has alpha
	alpha = im.mode == 'RGBA'
	
	# Pixel format
	# Option: p-___
	pfAlpha = {
		"4444": "ARGB4444",
		"6666": "ARGB6666",
		"8565": "ARGB8565",
		"8888": "ARGB8888"
	}
	pfSolid = {
		"565": "RGB565",
		"888": "RGB888"
	}
	pfAlphaMask = {
		"2": "A2",
		"4": "A4",
		"8": "A8"
	}
	pfBits = {
		"ARGB4444": 16,
		"ARGB6666": 24,
		"ARGB8565": 24,
		"ARGB8888": 32,
		"RGB565": 16,
		"RGB888": 24,
		"A2": 2,
		"A4": 4,
		"A8": 8
	}
	pfCodes = {
		"ARGB4444": '(uint8_t)craft::PixelFormat::ARGB4444',
		"ARGB6666": '(uint8_t)craft::PixelFormat::ARGB6666',
		"ARGB8565": '(uint8_t)craft::PixelFormat::ARGB8565',
		"ARGB8888": '(uint8_t)craft::PixelFormat::ARGB8888',
		"RGB565": '(uint8_t)craft::PixelFormat::RGB565',
		"RGB888": '(uint8_t)craft::PixelFormat::RGB888',
		"A2": '(uint8_t)craft::PixelFormat::Grayscale2',
		"A4": '(uint8_t)craft::PixelFormat::Grayscale4',
		"A8": '(uint8_t)craft::PixelFormat::Grayscale8'
	}
	pfTransparentColor = {
		"ARGB4444": '0',
		"ARGB6666": '0',
		"ARGB8565": '0',
		"ARGB8888": '0',
		"RGB565": '(uint32_t)craft::Color565::Transparent',
		"RGB888": '0xff00ff',
		"A2": '0',
		"A4": '0',
		"A8": '0'
	}
	pfmt = 'RGB565'
	if 'p' in options:
		pfmt = options['p']
	else:
		print('  WARNING: No destination pixel format specified. Use p-___ option to specify.')
		print('  Add it to the filename after a period. For example: mypixmap.p-RGB565.png')
	if pfmt in pfAlpha.keys():
		pfmt = pfAlpha[pfmt]
	elif pfmt in pfSolid.keys():
		pfmt = pfSolid[pfmt]
	elif pfmt in pfAlphaMask.keys():
		pfmt = pfAlphaMask[pfmt]
	elif not pfmt in pfAlpha.values() and not pfmt in pfSolid.values() and not pfmt in pfAlphaMask.values():
		pfmt = 'ARGB6666' if alpha else 'RGB565'
	print('  Using destination pixel format',pfmt)
	if (not alpha) and (pfmt in pfAlpha.values() or pfmt in pfAlpha.keys()):
		print('  WARNING: Source image does not contain alpha channel. Alpha will be set to full. This may result in a larger file than intended?')
	
	# Get image dimensions
	width, height = im.size
	tilewidth, tileheight = width, height
	rows, cols = 1, 1
	tilesize = tilewidth*tileheight

	# transparent color
	trns = pfTransparentColor[pfmt]
	if not trns == '0':
		if 'a' in options:
			trns = '0x'+options['a']
			print('  Setting transparent color',trns)
		else:
			print('  Assuming transparent color',trns)

	# Option: t-__x__
	# Are we splitting the image in to tiles?
	if 't' in options:
		tilesize = [int(x) for x in options['t'].split('x')]
		if len(tilesize)==2:
			tilewidth, tileheight = tilesize[:2]
			if (width%tilewidth==0) and (height%tileheight==0):
				rows = int(height/tileheight)
				cols = int(width/tilewidth)
				print('  Slicing',(cols*rows),'tiles at',tilewidth,'x',tileheight)
	else:
		print('  WARNING: No tiles. Destination image single large bitmap. Use t-__x__ option to specify.')
		print('  Add it to the filename after a period. For example: mypixmap.t-16x16.png')
				
	# Holds pixel data
	p = []
	pixels = []
	
	# steps tiles
	a = 255
	convertFunc = convertPixelFuncs[pfmt]
	for row in range(rows):
		for col in range(cols):
			# step pixels in tile
			for y in range(tileheight):
				for x in range(tilewidth):
					if alpha:
						# get pixels including alpha
						r,g,b,a = im.getpixel((col*tilewidth+x,row*tileheight+y))
					else:
						r,g,b = im.getpixel((col*tilewidth+x,row*tileheight+y))
					if alpha and a == 0 and pfmt in pfAlpha.values():
						# Every fully transparent pixel is stored the same way
						r,g,b = 0,0,0
					pixels.append(tuple(convertFunc(a,r,g,b)))

	# Option: i-auto
	# Store the pixels as indexes into a palette
	palette = None
	if 'i' in options:
		if pfmt in pfAlphaMask.values():
			print('  WARNING: The i option is not available for the format',pfmt,'and is ignored.')
		else:
			palette = []
			# The transparent color is the first color of the palette
			if alpha and pfmt in pfAlpha.values():
				palette.append(tuple(convertFunc(0,0,0,0)))
			for px in pixels:
				if px not in palette:
					palette.append(px)
			if len(palette) > 256:
				print('  WARNING: The image has',len(palette),'colors. A palette holds at most 256, so the i option is ignored.')
				palette = None
	indexBits = 0
	if palette is None:
		for px in pixels:
			p += px
	else:
		# The smallest number of bits that holds an index
		indexBits = 1
		while (1 << indexBits) < len(palette):
			indexBits += 1
		print('  Palette of',len(palette),'colors. Each pixel is an index of',indexBits,'bits')
		# Indexes are packed from the most significant bit, and can cross a byte boundary
		lookup = {color: index for index, color in enumerate(palette)}
		bits = 0
		bitCount = 0
		for px in pixels:
			bits = (bits << indexBits) | lookup[px]
			bitCount += indexBits
			while bitCount >= 8:
				bitCount -= 8
				p.append((bits >> bitCount) & 0xff)
		if bitCount:
			p.append((bits << (8 - bitCount)) & 0xff)

	# Convert part-byte pixels to full bytes
	p2 = []
	if pfmt in pfAlphaMask.values() and not (pfBits[pfmt] == 8):
		b = pfBits[pfmt]
		n = 8/b
		px = 0
		i = n
		for pc in p:
			i -= 1
			px |= (pc << int(i*b))
			if i == 0:
				p2 += [px]
				i = n
				px = 0
		if i != n:
			p2 += [px]
		p = p2

	# Output to file
	outstr += '#pragma once\n\n'
	outstr += '#include "data/Pixmap.h"\n\n'
	print(' ',len(p),'bytes in output as 8-bit words')
	if palette is not None:
		pbytes = [b for color in palette for b in color]
		outstr += '// Palette of length '+str(len(palette))+' as '+pfmt+' in '+str(len(pbytes))+' bytes\n'
		outstr += 'static const uint8_t '+name+'_palette[] = {\n'
		for i in range(0, len(pbytes), 16):
			outstr += '\t' + ''.join('0x{:02x},'.format(pc) for pc in pbytes[i:i+16]) + '\n'
		outstr += '};\n\n'
		outstr += '// '+str(width*height)+' pixels packed as '+str(indexBits)+'-bit indexes in '+str(len(p))+' bytes\n'
	else:
		outstr += '// '+str(width*height)+' pixels as '+pfmt+' in '+str(len(p))+' bytes\n'
	outstr += 'static const uint8_t '+name+'_data[] = {\n'
	# Step bytes and output in rows of 16
	for i in range(0, len(p), 16):
		outstr += '\t' + ''.join('0x{:02x},'.format(pc) for pc in p[i:i+16]) + '\n'
	outstr += '};\n\n'

	outstr += '// Pixmap at '+str(width)+'x'+str(height)+' pixels as '+str(cols)+'x'+str(rows)+' tiles\n'
	outstr += 'static const craft::PixmapData '+name+' = {\n'
	outstr += '\t.header = 0xB5707801,\n'
	if palette is not None:
		outstr += '\t.pixelFormat = ('+str(len(palette)-1)+' << 8) | (uint8_t)craft::PixelFormat::Palette | '+pfCodes[pfmt]+',\n'
		outstr += '\t.transparentColor = 0,\n'
	else:
		outstr += '\t.pixelFormat = '+pfCodes[pfmt]+',\n'
		outstr += '\t.transparentColor = '+trns+',\n'
	outstr += '\t.width = '+str(width)+',\n'
	outstr += '\t.height = '+str(height)+',\n'
	outstr += '\t.tileWidth = '+str(tilewidth)+',\n'
	outstr += '\t.tileHeight = '+str(tileheight)+',\n'
	outstr += '\t.palette = '+(name+'_palette' if palette is not None else 'nullptr')+',\n'
	outstr += '\t.data = '+name+'_data,\n'
	outstr += '};\n'

	return outstr
			
# If called directly (ignored if run by another script)
if __name__ == '__main__':
	if len(sys.argv) > 1:
		# Process one image
		processImageFile(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
	else:
		# Process all files in the resources folder
		folder_path = path.normpath(path.join(path.dirname(path.abspath(__file__)), '../../../resources/'))
		processImageFilesFromFolder(folder_path)
		# Wait before exit for user to read messages
		print()
		input("Press enter to close")