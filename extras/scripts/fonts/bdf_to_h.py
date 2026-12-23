from glob import glob
from os import path
from PIL import Image
import re

###
### Compile BDF fonts to c header files
###

# There are two ways that this script can be called:
# 1. Directly from the command line. This will step through all the BDF files in the
#    resources folder and create a header file for each one.
# 2. As a module from another script. In this case, call processFontFilesFromFolder()
#    with the path to a folder as an argument to process all bdf files in that folder.
#    Alternatively, call processFile to process a single file. The header and the name
#	 of the font are returned as strings.

# Many thanks to original c code from Paul Stoffregen used as reference
# https://github.com/PaulStoffregen/ILI9341_t3/blob/master/extras/bdf_to_ili9341.c

###
### Code starts here
###

# debug
debug = False
def log(*args):
	global debug
	if debug:
		print(*args)

# slugify a string
def slugify(text):
    text = text.lower()
    return re.sub(r'[\W_]+', '_', text)

# Class to convert BDF
class BdfUtil:

	# Constructor
	def __init__(self):
		self.reset()

	def reset(self):
		self.output_state_byte = 0
		self.output_state_bitcount = 0
		self.output_state_bytecount = 0
		self.output_state_linelen = 0
		self.bits_per_pixel = 1
		self.bpp_index = 0
		self.bpp_mask = 0b00000001
		self.pix_per_byte = 8
		self.bits_width = 0
		self.bits_height = 0
		self.bits_xoffset = 0
		self.bits_yoffset = 0
		self.bits_delta = 0
		self.outstr = ''

	# function defs
	def bits_required_unsigned(self, max):
		n = 1
		if (max < 0): max = 0
		while max >= (1 << n): n+=1
		return n

	def bits_required_signed(self, min, max):
		n = 2
		if (min > 0): min = 0
		if (max < 0): max = 0
		while min < -(1 << (n-1)): n+=1
		while max >= (1 << (n-1)): n+=1
		return n

	def pixel(self, glyph, x, y):
		if x >= glyph['width']: return 0
		if y >= glyph['height']: return 0
		# grab the correct byte
		#b = glyph['data'][(((glyph['width'] + 7) >> 3) * y) + (x >> 3)];
		b = glyph['data'][(((glyph['width']*self.bits_per_pixel + 7) >> 3) * y) + (x >> (3-self.bpp_index))]
		# firstly, adjust x to current byte
		x = x % self.pix_per_byte
		# now move pixel to least significant spot
		b = b >> int((self.pix_per_byte-x-1)*self.bits_per_pixel)
		# finally return pixel value using mask
		b = b & self.bpp_mask
		return b

	def output_newline(self):
		if self.output_state_linelen > 0:
			self.outstr += '\n'
			self.output_state_linelen = 0

	def output_bit(self, bit):
		bitmask = 1 << (7 - self.output_state_bitcount)
		if bit: self.output_state_byte |= bitmask
		else: self.output_state_byte &= ~bitmask
		
		self.output_state_bitcount += 1
		if self.output_state_bitcount >= 8:
			self.output_state_bitcount = 0
			self.outstr += '0x'+format(self.output_state_byte, '02x')+','
			self.output_state_bytecount+=1
			self.output_state_linelen+=1
			if self.output_state_linelen >= 10: self.output_newline()
			self.output_state_byte = 0

	def output_number(self, num, bits):
		while bits > 0:
			self.output_bit(num & (1 << (bits-1)))
			bits -= 1

	def output_line(self, glyph, y):
		for x in range(0, glyph['width']):
			self.output_number(self.pixel(glyph, x, y),self.bits_per_pixel)

	def output_pad_to_byte(self):
		while (self.output_state_bitcount > 0): self.output_bit(0)

	def lines_identical(self, glyph, y1, y2):
		for x in range(0, glyph['width']):
			if (self.pixel(glyph, x, y1) != self.pixel(glyph, x, y2)): return 0
		return 1

	def num_lines_identical(self, glyph, y):
		y2 = y+1
		for y2 in range(y+1, glyph['height']):
			if not self.lines_identical(glyph, y, y2): break
		return y2 - y - 1

	def output_glyph(self, glyph):
		self.output_number(0, 3) # reserved bits, intended to identify future formats
		self.output_number(glyph['width'], self.bits_width)
		self.output_number(glyph['height'], self.bits_height)
		self.output_number(glyph['xoffset'], self.bits_xoffset)
		self.output_number(glyph['yoffset'], self.bits_yoffset)
		self.output_number(glyph['delta'], self.bits_delta)

		# Change for v2.3
		# AA fonts have pixel data aligned to byte boundary, and don't have leading
		# bit to indicate duplicate lines (i.e. duplicate lines are not supported).
		y = 0
		if self.bits_per_pixel==1:
			while y < glyph['height']:
				identical_count = self.num_lines_identical(glyph, y)
				if (identical_count == 0):
					self.output_bit(0)
					self.output_line(glyph, y)
				else:
					self.output_bit(1)
					if identical_count > 6: identical_count = 6
					self.output_number(identical_count - 1, 3)
					self.output_line(glyph, y)
					y += identical_count
				y+=1
		else:
			self.output_pad_to_byte()
			while y < glyph['height']:
				self.output_line(glyph, y)
				y+=1

		self.output_pad_to_byte()
		
	# Process a single file
	def processFont(self, f, font_name):
		# Open raw file and grab properties

		glyphs = {}
		glyph_data = []
		process_glyph = False
		process_data = False
		version = 1
		line_space = 0
		cap_height = 0
		is_bold = False
		is_italic = False
		font_size = 0
		family_name = ''
		found_ascent = False
		font_ascent = 0
		found_descent = False
		font_descent = 0
		found_encoding = False
		encoding = 0
		found_dwidth = False
		dwidth_x = 0
		dwidth_y = 0
		found_bbx = False
		bbx_width = 0
		bbx_height = 0
		bbx_xoffset = 0
		bbx_yoffset = 0
		linenum = 0
		expect_line = 0
		expect_bytes = 0
		encoding_start1 = 0
		encoding_end1 = 0
		encoding_start2 = 0
		encoding_end2 = 0
		
		for line in f:
			linenum += 1
			prop = line.split(" ", 1)
			if len(prop)>0:
				prop[0] = prop[0].strip()
			if len(prop)>1:
				prop[1] = prop[1].strip()
				props = prop[1].split(" ")
			else: props = []

			# process font header
			if not process_glyph:
				# Exit header mode (enter glyph mode)
				if prop[0] == 'STARTCHAR':
					found_encoding = False
					found_dwidth = False
					found_bbx = False
					process_data = False
					process_glyph = True
					if len(glyphs)==0: print('  FAMILY_NAME:'+family_name+', SIZE:'+str(font_size)+', '+str(self.bits_per_pixel)+'bpp') 
					log('  FOUND',prop[1])
				# Collect header properties
				elif prop[0] == 'SIZE':
					font_size = int(props[0])
				elif prop[0] == 'FAMILY_NAME':
					family_name = prop[1].strip().strip('\"').replace(' ','')
				elif prop[0] == 'WEIGHT_NAME':
					if 'Bold' in prop[1]:
						is_bold = True
				elif prop[0] == 'SLANT':
					if '\"I\"' in prop[1]:
						is_italic = True
				elif prop[0] == 'bits_per_pixel':
					self.bits_per_pixel = int(prop[1])
					if (self.bits_per_pixel>1):
						version = 23
						if (self.bits_per_pixel==2): self.bpp_index = 1
						elif (self.bits_per_pixel==4): self.bpp_index = 2
						elif (self.bits_per_pixel==8): self.bpp_index = 3
						else: raise Exception('bits_per_pixel not supported, at line '+str(linenum))
						self.bpp_mask = (1 << self.bits_per_pixel)-1
						self.pix_per_byte = 8/self.bits_per_pixel
				elif prop[0] == 'FONT_ASCENT':
					found_ascent = True
					font_ascent = int(prop[1])
				elif prop[0] == 'FONT_DESCENT':
					found_descent = True
					font_descent = int(prop[1])

			# process glyphs 
			elif not process_data:
				# Encoding is the ascii number
				if prop[0] == 'ENCODING':
					found_encoding = True
					encoding = int(prop[1])
					log('    Encoding',encoding)
					if encoding_start2>0:
						if encoding != (encoding_end2+1): raise Exception('ENCODING more than 2 encoding ranges ('+encoding_start1+'-'+encoding_end1+', '+encoding_start2+','+encoding_end2+'), at line '+str(linenum))
						encoding_end2 = encoding
					elif encoding_start1>0:
						if encoding != (encoding_end1+1):
							encoding_start2 = encoding
							encoding_end2 = encoding
						else:
							encoding_end1 = encoding
					else:
						encoding_start1 = encoding
						encoding_end1 = encoding
				elif prop[0] == 'DWIDTH':
					found_dwidth = True
					dwidth_x = int(props[0])
					dwidth_y = int(props[1])
					log('    DWIDTH',dwidth_x,dwidth_y)
					if (dwidth_x < 0): raise Exception('DWIDTH x negative, at line '+str(linenum))
					if (dwidth_y != 0): raise Exception('DWIDTH y not zero, at line '+str(linenum))
				elif prop[0] == 'BBX':
					found_bbx = True
					bbx_width = int(props[0])
					bbx_height = int(props[1])
					bbx_xoffset = int(props[2])
					bbx_yoffset = int(props[3])
					log('    BBX',bbx_width,bbx_height,bbx_xoffset,bbx_yoffset)
					if (bbx_width < 0): raise Exception('BBX width negative, line '+str(linenum))
					if (bbx_height < 0): raise Exception('BBX height negative, line '+str(linenum))
				elif prop[0] == 'BITMAP':
					log('    BITMAP')
					if not found_encoding: raise Exception('missing ENCODING, line '+str(linenum))
					if not found_dwidth: raise Exception('missing DWIDTH, line '+str(linenum))
					if not found_bbx: raise Exception('missing BBX, line '+str(linenum))
					expect_lines = bbx_height
					expect_bytes = ((bbx_width * self.bits_per_pixel) + 7) >> 3
					glyph_data = []
					process_data = True

			# process glyph data
			else:
				if expect_lines > 0 and expect_bytes > 0:
					data = prop[0]
					for i in range(expect_bytes):
						try:
							glyph_data.append( int(data[0:2],16) )
						except:
							raise Exception('Non-hex char on line, line '+str(linenum))
						data = data[2:]
					expect_lines -= 1
				else:
					if prop[0] == 'ENDCHAR':
						process_glyph = False
						glyphs[str(encoding)] = { 'width': bbx_width, 'height': bbx_height, 'xoffset': bbx_xoffset, 'yoffset': bbx_yoffset, 'delta': dwidth_x, 'encoding': encoding, 'data': glyph_data }
					else:
						raise Exception('ENDCHAR expected, line '+str(linenum))

		if found_ascent and found_descent:
			line_space = font_ascent + font_descent
		# Capital E is char 69. This is used for general 'cap height'
		if '69' in glyphs and 'data' in glyphs['69']:
			cap_height = glyphs['69']['height'] + glyphs['69']['yoffset']

		# File finished processing
		log('  Line space:',line_space)
		log('  Cap height:',cap_height)

		# Compute_min_max
		max_width=0
		max_height=0
		max_delta=0
		min_xoffset=0
		max_xoffset=0
		min_yoffset=0
		max_yoffset=0
		for glyph in glyphs.values():
			#if glyph['encoding'] == 0: glyph['encoding'] = index of loop; ???
			if (glyph['width'] > max_width): max_width = glyph['width']
			if (glyph['height'] > max_height): max_height = glyph['height']
			if (glyph['xoffset'] < min_xoffset): min_xoffset = glyph['xoffset']
			if (glyph['xoffset'] > max_xoffset): max_xoffset = glyph['xoffset']
			if (glyph['yoffset'] < min_yoffset): min_yoffset = glyph['yoffset']
			if (glyph['yoffset'] > max_yoffset): max_yoffset = glyph['yoffset']
			if (glyph['delta'] > max_delta): max_delta = glyph['delta']

		self.bits_width =   self.bits_required_unsigned(max_width)
		self.bits_height =  self.bits_required_unsigned(max_height)
		self.bits_xoffset = self.bits_required_signed(min_xoffset, max_xoffset)
		self.bits_yoffset = self.bits_required_signed(min_yoffset, max_yoffset)
		self.bits_delta =   self.bits_required_unsigned(max_delta)

		# start header file
		self.outstr = '#pragma once\n\n'
		self.outstr += '#include "display/PackedBDF.h"\n\n'

		# output the glyph data
		self.outstr += 'static const unsigned char '+font_name+'_data[] = {\n'
		for glyph in glyphs.values():
			glyph['byteoffset'] = self.output_state_bytecount
			self.output_glyph(glyph)
		self.output_newline();
		self.outstr = self.outstr[:-2]+' };\n'
		datasize = self.output_state_bytecount
		self.outstr += '/* font data size: '+str(datasize)+' bytes */\n\n'
		bits_index = self.bits_required_unsigned(self.output_state_bytecount)

		# output the index
		self.outstr += 'static const unsigned char '+font_name+'_index[] = {\n'
		for glyph in glyphs.values():
			self.output_number(glyph['byteoffset'], bits_index)
		self.output_pad_to_byte()
		self.output_newline()
		self.outstr = self.outstr[:-2]+' };\n'
		indexsize = self.output_state_bytecount - datasize
		self.outstr += '/* font index size: '+str(indexsize)+' bytes */\n\n'

		# output font structure
		self.outstr += 'const craft::packedbdf_t '+font_name+' = {\n'
		self.outstr += '\t'+font_name+'_index,\n'
		self.outstr += '\t0,\n'
		self.outstr += '\t'+font_name+'_data,\n'
		if self.bits_per_pixel > 1:
			self.outstr += '\t23,\n'								# version 2.3
			self.outstr += '\t'+str(self.bpp_index)+',\n'			# lower 2 bits of reserved byte indicate bpp
		else:
			self.outstr += '\t1,\n'	# version 1
			self.outstr += '\t0,\n'	# reserved byte empty
		self.outstr += '\t'+str(encoding_start1)+',\n'
		self.outstr += '\t'+str(encoding_end1)+',\n'
		self.outstr += '\t'+str(encoding_start2)+',\n'
		self.outstr += '\t'+str(encoding_end2)+',\n'
		self.outstr += '\t'+str(bits_index)+',\n'
		self.outstr += '\t'+str(self.bits_width)+',\n'
		self.outstr += '\t'+str(self.bits_height)+',\n'
		self.outstr += '\t'+str(self.bits_xoffset)+',\n'
		self.outstr += '\t'+str(self.bits_yoffset)+',\n'
		self.outstr += '\t'+str(self.bits_delta)+',\n'
		self.outstr += '\t'+str(line_space)+',\n'
		self.outstr += '\t'+str(cap_height)+'\n'
		self.outstr += '};\n'
		
		# Message
		print('  Processed',str(len(glyphs.values())),'glyphs. Index is',str(indexsize),'bytes. Data is',str(datasize),'bytes.')

		return self.outstr

# Get list of BDF files in the resources folder
def processFontFilesFromFolder(folder_path):
	bdf_util = BdfUtil()
	resources = glob('*.bdf', root_dir=folder_path)
	for file in list(resources):

		# Split the filename by dot to get the parts
		filename = path.basename(file)
		
		# Some useful messages to console
		print()
		print('Processing',filename,'(bdf)')

		# Open the file and process it
		font_name = slugify(filename.split('.')[0])
		f = open(folder_path + '/' + file, "rt")

		bdf_util.reset()
		outstr = bdf_util.processFont(f, font_name)
		f.close()

		# Write the output to a file
		outfile = open(folder_path + '/' + font_name+'.h', 'w')
		outfile.write(outstr)
		outfile.close()
		print('  Saved as '+font_name+'.h')

# If called directly (ignored if run by another script)
if __name__ == '__main__':
	# Process all files in the resources folder
	folder_path = path.normpath(path.join(path.dirname(path.abspath(__file__)), '../../../resources/'))
	processFontFilesFromFolder(folder_path)
	# Wait before exit for user to read messages
	print()
	input("Press enter to close")