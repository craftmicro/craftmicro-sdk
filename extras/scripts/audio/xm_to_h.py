from glob import glob
from os import path
import re

###
### Compile XM module to c header files
###

# There are two ways that this script can be called:
# 1. Directly from the command line. It will process all XM files in the resources
#    folder and generate a header file for each.
# 2. As a function call from another script. Call processXmFilesFromFolder to
#    process all XM files in a given folder. Call processXmFile to process a single
#    XM file to a header. The header will be returned as a string.

###
### Code starts here
###

# slugify a string
def slugify(text):
    text = text.lower()
    return re.sub(r'[\W_]+', '_', text)

def processXmFile(f, name):
	# Open raw file and step bytes
	c = 1
	b = 1
	
	byte = f.read(1)
	outstr = ' {:3d}'.format(byte[0])
	while byte:
		byte = f.read(1)
		if byte:
			outstr += ',{:3d}'.format(byte[0])
			c += 1
			b += 1
			if c == 64:
				outstr += '\n'
				c = 0
	
	# Generate file header
	outstr = '// XM tracker module as byte array\n' + outstr
	outstr = 'const char '+name+'[] = {\n' + outstr		
					
	# End file
	outstr += '};\n'
	outstr += 'const uint32_t '+name+'_size = '+str(b)+';\n'
	
	# console
	print(' ',b,'bytes in output')
				
	return outstr	

def processXmFilesFromFolder(folder_path):
	# Get list of XM files in the folder
	resources = glob('*.xm', root_dir=folder_path)
	for file in list(resources):

		# Split the filename by dot to get the parts
		filename = path.basename(file)
		fileparts = filename.split('.')
		if len(fileparts) < 2:
			continue
		
		# first and last parts of filename are name and extn
		name = slugify(fileparts.pop(0))
		
		# Some useful messages to console
		print()
		print('Processing',filename,'(mod)')

		f = open(folder_path + '/' + file, "rb")
		outstr = processXmFile(f, name)
		f.close()

		# save
		outfile = open(folder_path+'/'+name+'.h', 'w')
		outfile.write(outstr)
		outfile.close()
		print('  Saved as '+name+'.h')
				
# If called directly as as script
if __name__ == '__main__':
	# Process all files in the resources folder
	folder_path = path.normpath(path.join(path.dirname(path.abspath(__file__)), '../../../resources/'))
	processXmFilesFromFolder(folder_path)
	# Wait before exit for user to read messages
	print()
	input("Press enter to close (audio)")