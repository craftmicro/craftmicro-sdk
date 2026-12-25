--
-- Script to create a pixmap from Aseprite
-- Requires Aseprite v1.3rc6 or higher
--
-- Supported by:
--   CraftMicro SDK (c++, microcontrollers)
--
-- Usage (first time):
--   1) Open Aseprite
--   2) Go to File > Scripts > Open scripts folder
--   3) Copy this file to the scripts folder
--   4) In Aseprite, go to File > Scripts > Rescan scripts folder
--   5) Run the script: File > Scripts > pixmap
--
-- Usage:
--   1) File > Scripts > pixmap
--

-- Dialog for options
local sprite = app.sprite
local cel = nil
local dlg = Dialog()

toggleCrop = function()
    if dlg.data.crop == true then
        if dlg.data.tilew == sprite.width and dlg.data.tileh == sprite.height then
            dlg:modify{ id="tilew", text=tostring(cel.bounds.width) }
            dlg:modify{ id="tileh", text=tostring(cel.bounds.height) }
        end
    else
        if dlg.data.tilew == cel.bounds.width and dlg.data.tileh == cel.bounds.height then
            dlg:modify{ id="tilew", text=tostring(sprite.width) }
            dlg:modify{ id="tileh", text=tostring(sprite.height) }
        end
    end
    dlg:repaint()
end

toggleTiled = function()
    dlg:modify{ id="tilew", enabled=dlg.data.tiled }
    dlg:modify{ id="tileh", enabled=dlg.data.tiled }
    toggleCrop()
end

importFileSelected = function()
    dlg:close()
end

-- Import section
dlg:separator{ text="Import" }
dlg:file{ id="file", label="Select pixmap file", title="Select a file", open=true, save=false, focus=true, filetypes={ "h" }, onchange=importFileSelected }
-- Export section
if sprite ~= nil then
    cel = sprite.cels[1]
    if cel ~= nil then
        dlg:separator{ text="Export" }
        dlg:entry{ id="name", label="Name", text=app.fs.fileTitle(sprite.filename) }
        dlg:combobox{ id="format", label="Color format", option="RGB565", options={
            "RGB565 (65,536 no alpha)",
            "RGB888 (fullcolor no alpha)",
            "ARGB8565 (65,536 with alpha)",
            "ARGB8888 (fullcolor with alpha)",
            "ARGB6666 (262,144 with alpha)",
            "ARGB4444 (4,096 with alpha)",
            "Grayscale8 (256 levels)",
            "Grayscale4 (32 levels)",
            "Grayscale2 (4 levels)",
            "Grayscale1 (mono, back/white)" } }
        dlg:check{ id="indexed", label="Indexed", selected=true }
        dlg:check{ id="crop", label="Crop", selected=false, onclick=toggleCrop }
        dlg:check{ id="tiled", label="Tiled", selected=false, onclick=toggleTiled }
        dlg:newrow{ always=false }
        dlg:number{ id="tilew", label="Tile size", text=tostring(cel.bounds.width), enabled=false, decimals=0 }
        dlg:number{ id="tileh", text=tostring(cel.bounds.height), enabled=false, decimals=0 }
        dlg:newrow{ always=true }
        dlg:button{ id="export", text="Export" }
        dlg:separator{ text="Debug" }
        dlg:check{ id="log", label="Log to console", selected=false }
    end
end
dlg:show()

-- Log to console
log = function(str)
    if dlg.data.log then
        print(str)
    end
end

-- Slugify a string
slugify = function(str, sep)
    return string.gsub(string.gsub(string.gsub(string.lower(str),"[-_]",sep),"[^ a-z0-9-_]",""),"[ ]+",sep)
end

-- Trim both ends of a string
trim = function(s)
    local n = s:find"%S"
    return n and s:match(".*%S", n) or ""
end

-- Color conversion
colorToGrayscale = function(color)
    -- 0.3 x Red + 0.59 x Green + 0.11 x Blue
    return color.red*0.3 + color.green*0.59 + color.blue*0.11
end
colorToInt = function(color, format)
    local r = math.floor(color.red)
    local g = math.floor(color.green)
    local b = math.floor(color.blue)
    local a = math.floor(color.alpha)
    if format == "RGB565" then
        return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    elseif format == "RGB888" then
        return (r<< 16) | (g << 8) | b
    elseif format == "ARGB8565" then
        return (a << 16) | ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    elseif format == "ARGB8888" then
        return (a << 24) | (r << 16) | (g << 8) | b
    elseif format == "ARGB6666" then
        return ((color.alpha >> 2) << 18) | ((color.red >> 2) << 12) | ((color.green >> 2) << 6) | (color.blue >> 2)
    elseif format == "ARGB4444" then
        return ((color.alpha >> 4) << 12) | ((color.red >> 4) << 8) | ((color.green >> 4) << 4) | (color.blue >> 4)
    elseif format == "Grayscale8" then
        return math.floor(colorToGrayscale(color))
    elseif format == "Grayscale4" then
        return math.floor(colorToGrayscale(color)/16)
    elseif format == "Grayscale2" then
        return math.floor(colorToGrayscale(color)/64)
    elseif format == "Grayscale1" then
        return colorToGrayscale(color) > 127 and 1 or 0
    end
end
colorFormatBitSize = function(format)
    if format == "RGB565" then
        return 16
    elseif format == "RGB888" then
        return 24
    elseif format == "ARGB8565" then
        return 24
    elseif format == "ARGB8888" then
        return 32
    elseif format == "ARGB6666" then
        return 24
    elseif format == "ARGB4444" then
        return 16
    elseif format == "Grayscale8" then
        return 8
    elseif format == "Grayscale4" then
        return 4
    elseif format == "Grayscale2" then
        return 2
    elseif format == "Grayscale1" then
        return 1
    end
end
intToColor = function(value, format)
    if format == "RGB565" then
        local r = (value >> 11) & 0x1F
        local g = (value >> 5) & 0x3F
        local b = value & 0x1F
        return Color{red=(r << 3) | (r >> 2), green=(g << 2) | (g >> 4), blue=(b << 3) | (b >> 2), alpha=255}
    elseif format == "RGB888" then
        return Color{red=(value >> 16) & 0xFF, green=(value >> 8) & 0xFF, blue=value & 0xFF, alpha=255}
    elseif format == "ARGB8565" then
        local a = (value >> 16) & 0xFF
        local r = (value >> 11) & 0x1F
        local g = (value >> 5) & 0x3F
        local b = value & 0x1F
        return Color{red=(r << 3) | (r >> 2), green=(g << 2) | (g >> 4), blue=(b << 3) | (b >> 2), alpha=a}
    elseif format == "ARGB8888" then
        return Color{red=(value >> 16) & 0xFF, green=(value >> 8) & 0xFF, blue=value & 0xFF, alpha=(value >> 24) & 0xFF}
    elseif format == "ARGB6666" then
        local a = (value >> 18) & 0x3F
        local r = (value >> 12) & 0x3F
        local g = (value >> 6) & 0x3F
        local b = value & 0x3F
        return Color{red=(r << 2) | (r >> 4), green=(g << 2) | (g >> 4), blue=(b << 2) | (b >> 4), alpha=(a << 2) | (a >> 4)}
    elseif format == "ARGB4444" then
        local a = (value >> 12) & 0xF
        local r = (value >> 8) & 0xF
        local g = (value >> 4) & 0xF
        local b = value & 0xF
        return Color{red=(r << 4) | r, green=(g << 4) | g, blue=(b << 4) | b, alpha=(a << 4) | a}
    elseif format == "Grayscale8" then
        return Color{red=value, green=value, blue=value, alpha=255}
    elseif format == "Grayscale4" then
        return Color{red=value*16, green=value*16, blue=value*16, alpha=255}
    elseif format == "Grayscale2" then
        return Color{red=value*64, green=value*64, blue=value*64, alpha=255}
    elseif format == "Grayscale1" then
        return Color{red=value*255, green=value*255, blue=value*255, alpha=255}
    end
end

-- Table tools for palette
table.findColor = function(t, color, format)
    if color.alpha == 0 then
        return 1
    end
    local colorv = colorToInt(color, format)
    for k,v in pairs(t) do
        if v == colorv then
            return k
        end
    end
    return nil
end
table.addColor = function(t, color, format)
    local index = table.findColor(t, color, format)
    if index == nil then
        index = #t + 1
        t[index] = colorToInt(color, format)
    end
    return index
end

-- Bit packing
pack = function(data, bits)
    local output = {}
    -- Values that are 1 or more bytes
    if bits >= 8 then
        for k,v in pairs(data) do
            local b = bits
            while b >= 8 do
                output[#output + 1] = (v >> (b - 8)) & 0xFF
                b = b - 8
            end
        end
        return output
    end
    -- Values that are less than 1 byte
    local bitIndex = 0 -- offset into byte
    local outIndex = 1 -- offset into output
    local mask = (1 << bits) - 1
    local count = 0
    output[outIndex] = 0
    for k,v in pairs(data) do
        v = v & mask -- ensure value is within range
        output[outIndex] = output[outIndex] | (v << (8 - bitIndex - bits))
        bitIndex = bitIndex + bits
        if bitIndex >= 8 then
            outIndex = outIndex + 1
            bitIndex = bitIndex - 8
            output[outIndex] = (v << (8 - bitIndex)) & 255
        end
    end
    return output
end



-- Bit unpacking
unpack = function(data, bits, max)
    local output = {}
    if bits >= 8 then
        local index = 1
        while index <= #data do
            local b = bits
            local v = 0
            while b > 0 do
                v = v << 8
                v = v | data[index]
                index = index + 1
                b = b - 8
            end
            output[#output + 1] = v
        end
    else
        local bitIndex = 0
        local index = 1
        local bitMask = (1 << bits) - 1
        while #output < max do
            local bitOffset = 8 - (bitIndex & 7) - bits
            local value = 0
            if bitOffset < 0 then
                value = ((data[index] << -bitOffset) | (data[index + 1] >> 8 + bitOffset)) & bitMask
            else
                value = (data[index] >> bitOffset) & bitMask
            end
            output[#output + 1] = value
            bitIndex = bitIndex + bits
            if bitIndex >= 8 then
                index = index + 1
                bitIndex = bitIndex - 8
            end
        end
    end
    return output
end

-- Output data
renderByteArray = function(data, tabs)
    local count = 0
    local output = ""
    for k,v in pairs(data) do
        if count % 16 == 0 then
            for i=1, tabs, 1 do
                output = output.."\t"
            end
        end
        output = output.."0x"..string.format("%02x", v)
        count = count + 1
        if count <= #data then
            output = output..","
        end
        if count % 16 == 0 then
            output = output.."\n"
        end
    end
    if count % 16 ~= 0 then
        output = output.."\n"
    end
    return output 
end

-- If the export button is clicked
if dlg.data.export then
    -- Output names
    local outputBaseName = dlg.data.name
    local outputId = slugify(outputBaseName, "-")
    local outputVar = slugify(outputBaseName, "_")
    local outputName = app.fs.joinPath(app.fs.filePath(sprite.filename), outputId)

    -- Color format (take dlg.data.format to first space)
    local format = string.match(dlg.data.format, "([^ ]+)")

    -- Set default transparent color (for non-indexed images)
    local transparentColor = colorToInt(Color{red=255, green=0, blue=255, alpha=255}, format)

    -- Check if output color format has alpha
    local hasAlpha = string.sub(format, 1, 1) == "A"

    -- Check if the output should be indexed
    local outputIndexed = dlg.data.indexed
    if string.sub(format, 1, 9) == "Grayscale" then
        outputIndexed = false
        transparentColor = 0
    end

    -- Duplicate the sprite so the existing is not changed
    local currentFrame = app.frame.frameNumber
    local source = Sprite(app.sprite)
    source:flatten()

    -- If the output is indexed, convert it, then convert it back to RGB
    if outputIndexed and (source.colorMode ~= ColorMode.INDEXED) then
        app.command.changePixelFormat{format="indexed"}  
    end
    if source.colorMode ~= ColorMode.RGB then
        app.command.changePixelFormat{format="rgb"}
    end

    -- Debug info
    local colorModes = { [0]="RGB", "GRAY", "INDEXED", "TILEMAP" }
    log("Creating LayeredSprite: "..outputId.." ("..format..")");
    log("  Source ColorMode: "..colorModes[source.colorMode])

    -- Prepare the source image
    local cel = source.layers[1]:cel(currentFrame)
    local image = cel.image
    if dlg.data.crop ~= true then
        -- If not cropping, ensure the image is the same size as the sprite
        local newImage = Image(sprite.width, sprite.height)
        newImage:drawImage(image, Point(cel.bounds.x, cel.bounds.y))
        image = newImage
    end

    -- Set up palette if indexed is selected
    local palette = {} -- 1-based
    if outputIndexed then
        -- Store a transparent color in first position
        if hasAlpha then
            palette[1] = colorToInt(Color{red=0, green=0, blue=0, alpha=0}, format)
            transparentColor = 0
        else
            palette[1] = transparentColor
        end
    end
    
    -- Set up data array and image size
    local pixels = {} --1-based
    local pixelIndex = 1
    local ow = image.width      -- output width
    local oh = image.height     -- output height

    -- Set up tiling
    local tilesx = 1
    local tilesy = 1
    local tw = dlg.data.tilew
    local th = dlg.data.tileh
    if dlg.data.tiled then
        if ow % tw ~= 0 then
            source:close()
            if sprite.width % tw == 0 then
                return app.alert("ERROR: Image width should be a multiple of tile width. Perhaps you selected 'crop' by accident?")
            elseif image.width % tw == 0 then
                return app.alert("ERROR: Image width should be a multiple of tile width. Perhaps you meant to select 'crop'?")
            end
            return app.alert("ERROR: Image width should be a multiple of tile width.")
        end
        if oh % th ~= 0 then
            source:close()
            if sprite.height % tw == 0 then
                return app.alert("ERROR: Image height should be a multiple of tile height. Perhaps you selected 'crop' by accident?")
            elseif image.height % tw == 0 then
                return app.alert("ERROR: Image height should be a multiple of tile height. Perhaps you meant to select 'crop'?")
            end
            return app.alert("ERROR: Image height should be a multiple of tile height.")
        end
        tilesx = math.ceil(ow / tw)
        tilesy = math.ceil(oh / th)
    else
        tw = ow
        th = oh
    end

    -- Process pixels
    log("  Output size: "..ow.."x"..oh)
    log("  Tiles: "..tilesx.."x"..tilesy.." tiles at "..tw.."x"..th)
    for ty=0, tilesy-1, 1 do
        for tx=0, tilesx-1, 1 do
            for y=0, th-1, 1 do
                for x=0, tw-1, 1 do
                    local color = Color(image:getPixel(tx*tw + x, ty*th + y))
                    -- Indexed color
                    if outputIndexed then
                        pixels[pixelIndex] = table.addColor(palette, color, format) - 1

                    -- Non-indexed color
                    else
                        if hasAlpha ~= true and color.alpha == 0 then
                            pixels[pixelIndex] = transparentColor
                        else
                            pixels[pixelIndex] = colorToInt(color, format)
                        end
                    end
                    pixelIndex = pixelIndex + 1
                end
            end
        end
    end

    -- Close the source sprite
    source:close()

    -- Create header file (output)
    local totalBytes = 28 --sizeof(PixmapData)
    local output = "#pragma once\n\n"
    output = output.."#include \"data/Pixmap.h\"\n\n"

    -- Output palette
    local palletVar = "nullptr"
    if outputIndexed then
        local bits = colorFormatBitSize(format)
        local bytes = pack(palette, bits)
        output = output.."// Palette of length "..#palette.." packed as "..bits.."-bit "..format.." in "..#bytes.." bytes\n"
        log("  Palette of length "..#palette.." packed as "..bits.."-bit "..format.." in "..#bytes.." bytes")
        output = output.."static const uint8_t "..outputVar.."_palette[] = {\n"
        output = output..renderByteArray(bytes, 1)
        output = output.."};\n\n"
        palletVar = outputVar.."_palette"
        totalBytes = totalBytes + #bytes
    end

    -- Output the pixel data
    local bits = colorFormatBitSize(format)
    if outputIndexed then
        bits = math.ceil(math.log(#palette) / math.log(2))
    end
    local bytes = pack(pixels, bits)
    if outputIndexed then
        local str = (ow * oh).." pixels packed as "..bits.."-bit indexes in "..#bytes.." bytes"
        output = output.."// "..str.."\n"
        log("  "..str)
    else
        local str = (ow * oh).." pixels packed as "..bits.."-bit "..format.." in "..#bytes.." bytes"
        output = output.."// "..str.."\n"
        log("  "..str)
    end
    output = output.."static const uint8_t "..outputVar.."_data[] = {\n"
    output = output..renderByteArray(bytes, 1)
    output = output.."};\n\n"
    totalBytes = totalBytes + #bytes

    -- Calculate pixel format value
    local formatValue = "(uint8_t)craft::PixelFormat::"..format
    if outputIndexed then
        formatValue =
            string.format("(%d << 8)", #palette - 1).." | "..
            "(uint8_t)craft::PixelFormat::Palette | "..
            formatValue;
        transparentColor = 0
    end

    -- Output the pixmap
    output = output.."// Pixmap at "..ow.."x"..oh.." pixels as "..tilesx.."x"..tilesy.." tiles\n"
    output = output.."static const craft::PixmapData "..outputVar.." = {\n"
    output = output.."\t.header = 0xB5707801,\n" -- "µpx" followed by version (0x01)
    output = output.."\t.pixelFormat = "..formatValue..",\n"
    output = output.."\t.transparentColor = "..transparentColor..",\n"
    output = output.."\t.width = "..ow..",\n"
    output = output.."\t.height = "..oh..",\n"
    output = output.."\t.tileWidth = "..tw..",\n"
    output = output.."\t.tileHeight = "..th..",\n"
    output = output.."\t.palette = "..palletVar..",\n"
    output = output.."\t.data = "..outputVar.."_data,\n"
    output = output.."};\n"

    --log(output)

    local file = io.open(outputName..".h", "w")
    file:write(output)
    file:close()

    log("  Total size of pixmap: "..totalBytes.." bytes")
    log("    Saved to "..outputName..".h")

    return
end

-- Extract data from a byte array in a string
extractByteArray = function(content, match)
    local start = string.find(content, match)
    if start == nil then return nil end
    start = string.find(content, "{", start)
    if start == nil then return nil end
    local stop = string.find(content, "}", start)
    if stop == nil then return nil end
    local data = string.sub(content, start+1, stop-1)
    data = data:gsub("[\n\r]", "") -- remove newlines
    local bytes = {}
    for word in string.gmatch(data, "([^,]+)") do
        word = trim(word)
        table.insert(bytes, tonumber(word:sub(3,4), 16))
    end
    return bytes
end

-- If a file is selected to import
if tostring(dlg.data.file) ~= "" then
    local file = dlg.data.file
    local content = ""
    if file then
        local f = io.open(file, "r")
        if f then
            content = f:read("*all")
            f:close()
        else
            return app.alert("ERROR: could not open file: "..file)
        end
    end
    log("Importing pixmap from "..file)

    -- Find the PixmapData object
    local start = string.find(content, "PixmapData")
    if start == nil then return app.alert("ERROR: could not find PixmapData object in file") end
    -- Find the = after the start
    finish = string.find(content, "=", start)
    if finish == nil then return app.alert("ERROR: could not find PixmapData object name in file") end
    local name = trim(string.sub(content, start + 11, finish - 1))
    log("  Found "..name)

    start = string.find(content, "{", start)
    if start == nil then return app.alert("ERROR: could not find start of PixmapData object in file") end

    -- Find the .header value. The first 6 characters should be "µpx" as B57078, and the last 2 are the version
    local header = string.match(content, "%.header%s*=%s*0x(%g+),", start)
    if header == nil then return app.alert("ERROR: could not find .header value in PixmapData object") end
    if string.sub(header, 1, 6) ~= "B57078" then return app.alert("ERROR: Pixmap header is not valid. The first 3 characters should be 'µpx' as 0xB57078") end
    local version = tonumber(string.sub(header, -2), 16)
    if version ~= 1 then return app.alert("ERROR: Only pixmap version 1 is supported. This pixmap is version "..version) end
    log("  Header correct: µpx v1")

    -- Find the pixelformat data
    local pixelFormat = string.match(content, "%.pixelFormat%s*=%s*([^,]+),", start)
    if pixelFormat == nil then return app.alert("ERROR: could not find .pixelFormat value in PixmapData object") end
    local pixelFormatArray = {}
    local paletteSize = 0
    local isIndexed = false
    for word in string.gmatch(pixelFormat, "([^|]+)") do
        table.insert(pixelFormatArray, trim(word))
    end
    if #pixelFormatArray == 2 or #pixelFormatArray > 3 or #pixelFormatArray == 0 then return app.alert("ERROR: Could not determine the pixel format from "..pixelFormat) end
    if #pixelFormatArray == 3 then
        isIndexed = true
        paletteSize = tonumber(string.match(pixelFormatArray[1], "%d+"))
    end
    pixelFormat = string.match(pixelFormatArray[#pixelFormatArray], "PixelFormat::(%g+)$")
    if pixelFormat == nil then return app.alert("ERROR: Could not determine the pixel format from "..testStr) end
    log("  Pixel format: "..pixelFormat)
    local colorBits = colorFormatBitSize(pixelFormat)

    -- Find the transparentColor value
    local transparentColor = string.match(content, "%.transparentColor%s*=%s*(%d+),", start)
    if transparentColor == nil then return app.alert("ERROR: could not find .transparentColor value in PixmapData object") end

    -- Find width and height
    local width = string.match(content, "%.width%s*=%s*(%d+),", start)
    if width == nil then return app.alert("ERROR: could not find .width value in PixmapData object") end
    local height = string.match(content, "%.height%s*=%s*(%d+),", start)
    if height == nil then return app.alert("ERROR: could not find .height value in PixmapData object") end

    -- Find tileWidth and tileHeight
    local tileWidth = string.match(content, "%.tileWidth%s*=%s*(%d+),", start)
    if tileWidth == nil then return app.alert("ERROR: could not find .tileWidth value in PixmapData object") end
    local tileHeight = string.match(content, "%.tileHeight%s*=%s*(%d+),", start)
    if tileHeight == nil then return app.alert("ERROR: could not find .tileHeight value in PixmapData object") end

    -- Find the palette data
    local palette = {}
    if isIndexed then
        local bytes = extractByteArray(content, "_palette%[%]")
        if bytes == nil then return app.alert("ERROR: could not find palette data in file") end
        palette = unpack(bytes, colorBits, paletteSize)
        log("Palette size: "..#palette)
        for k,v in pairs(palette) do
            palette[k] = intToColor(v, pixelFormat)
        end
        -- Ensure the transparent color is in the palette
        palette[transparentColor + 1] = Color{red=0, green=0, blue=0, alpha=0}
    end

    -- Find the pixel data
    local bytes = extractByteArray(content, "_data%[%]")
    local pixels = {}
    if isIndexed then
        local indexBits = math.ceil(math.log(#palette) / math.log(2))
        log("  Index bits: "..indexBits)
        pixels = unpack(bytes, indexBits, width * height)
        for k,v in pairs(pixels) do
            pixels[k] = palette[v + 1]
        end
    else
        pixels = unpack(bytes, colorBits, width * height)
        for k,v in pairs(pixels) do
            pixels[k] = intToColor(v, pixelFormat)
        end
    end
    if #pixels ~= width * height then return app.alert("ERROR: pixel count does not match width x height") end
    log("Pixel size: "..#pixels)

    -- Create a new sprite
    local sprite = Sprite(width, height)
    sprite.filename = name
    local cel = sprite.cels[1]
    local image = Image(width, height, ColorMode.RGBA)
    local tilesx = math.ceil(width / tileWidth)
    local tilesy = math.ceil(height / tileHeight)
    local index = 1
    for ty=0, tilesy-1, 1 do
        for tx=0, tilesx-1, 1 do
            for y=0, tileHeight-1, 1 do
                for x=0, tileWidth-1, 1 do
                    image:drawPixel(tx * tileWidth + x, ty * tileHeight + y, pixels[index])
                    index = index + 1
                end
            end
        end
    end
    cel.image = image
    if isIndexed then
        local paletteObj = Palette(#palette)
        for k,v in pairs(palette) do
            paletteObj:setColor(k - 1, v)
        end
        sprite:setPalette(paletteObj)
        app.command.changePixelFormat{format="indexed"}
    end
end
