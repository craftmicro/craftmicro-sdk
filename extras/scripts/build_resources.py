from os import path

###
### Compile resources to c header files
###

folder_path = path.normpath(path.join(path.dirname(path.abspath(__file__)), '../../resources/'))

###
### FONTS
###
from fonts.bdf_to_h import processFontFilesFromFolder
processFontFilesFromFolder(folder_path)

###
### IMAGES
###
from images.pixmap_to_h import processImageFilesFromFolder
processImageFilesFromFolder(folder_path)

###
### AUDIO
###
from audio.xm_to_h import processXmFilesFromFolder
processXmFilesFromFolder(folder_path)

###
### VECTOR DRAWINGS
###
from vector.svg_to_h import processSvgFilesFromFolder
processSvgFilesFromFolder(folder_path)
		
# Wait before exit for user to read messages
print()
input("Press enter to close")