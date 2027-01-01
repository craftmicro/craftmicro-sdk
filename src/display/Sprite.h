#pragma once

#include "display/DisplayObject.h"
#include "data/Pixmap.h"
#include "graphics/AffineSpan.h"
#include "graphics/Sampling.h"

namespace craft {

    /**
     * Blend modes supported by Sprite
     */
    enum class BlendMode {
        Normal,
        Stamp
    };

    /**
     * Flags for the orientation of a layer of a LayeredSprite (SpriteLayer::orientation)
     * E.g. rotate = Rotate90 | FlipH
     */
    typedef enum {
        None = 0,
        FlipH = 1,
        FlipV = 2,
        Rotate90 = 4,
    } Transform;

    /**
     * @brief A display object that draws one tile of a Pixmap.
     *
     * The tile is drawn with the blend mode in `blendMode`.
     *
     * The tile is drawn with the transform of the display object: any `rotation`
     * and any `scale`, and the transforms of the parents count as well. A negative
     * scale flips the tile: `scale(-1, 1)` horizontally, `scale(1, -1)` vertically.
     * The tile turns, scales and flips around the origin of the sprite, so with
     * the default origin (the top left corner) a flipped tile is drawn on the other
     * side of the position of the sprite. Set the origin to the centre
     * (`origin(OriginType::center)`) to transform the tile in place.
     *
     * `sampling` sets how the tile is read when it is scaled or turned. With
     * Sampling::bilinear (the default) each pixel of the display mixes the 4
     * pixels of the tile that are nearest to its centre, which gives smooth edges
     * inside the tile and a smooth outline (the tile is mixed with transparent
     * pixels around it, never with a neighbouring tile of the pixmap, and its
     * bounds are half a pixel of the tile larger on each side). The position
     * between two pixels of the tile has 4 steps. Sampling::bilinearFine is the
     * same with 256 steps: it takes more time (most for a sprite that is turned,
     * least for one that is only enlarged), and the difference shows only in a
     * tile with soft gradients that is enlarged many times, where
     * Sampling::bilinear has bands. With Sampling::nearest each pixel of the
     * display takes the color of the one pixel of the tile that its centre is
     * in; colors are not blended, so an enlarged or turned tile has hard pixel
     * edges. It is the fastest, and the choice for pixel art that must stay sharp.
     * At a scale below about 0.5 pixels of the tile are left out with every
     * setting, so a picture with fine detail can flicker while it moves.
     *
     * A rotation by a multiple of 90 degrees with a scale of 1 or -1 in each
     * direction is drawn fastest and is never mixed, because each pixel of the
     * display is then exactly one pixel of the tile. With nearest sampling a scale
     * without rotation is drawn faster than a rotation by another angle. With
     * the blend mode Stamp and bilinear sampling, the alpha of a pixel is the
     * mixed blue channel multiplied by the mixed alpha, so the outline of the
     * tile is smooth as well. A sprite whose scale is 0 in either
     * direction, or so small that one pixel of the display covers more than 16000
     * pixels of the tile, draws nothing.
     */
    class Sprite : public Pixmap, public DisplayObject, public MemoryPool<Sprite> {
    public:
        /**
         * Create a new object or take one from the pool
         * @param pixmapData The pixmap to use
         * @param tileIndex  The index of the active tile
         * @return The new or recycled object
         */
        static Sprite* Create(const PixmapData* pixmapData, uint16_t tileIndex = 0);

        /**
         * @brief Reset the sprite back to defaults
         */
        void reset() override;

        /**
         * Update the display object.
         * @param	dt 			    Time since last update in seconds
         * @param   isRenderUpdate  True if this update is during the render phase, false otherwise
         */
        void update(float_t dt, boolean isRenderUpdate = false) override;

        /**
         * The index of the tile within the pixmap.
         */
        uint16_t tileIndex;

        /**
         * Blend mode for sprite
         */
        BlendMode blendMode = BlendMode::Normal;

        /**
         * Color (used for some blend modes)
         */
        color888 color;

        /**
         * @brief Get how the tile is read when it is scaled or turned
         * @return The sampling
         */
        Sampling sampling() const {
            return _sampling;
        }

        /**
         * @brief Set how the tile is read when it is scaled or turned
         * @param value Sampling::bilinear (the default), Sampling::bilinearFine or Sampling::nearest (see the description of the class)
         */
        void sampling(Sampling value);

        /**
         * Set the pixmap and the tileIndex that the sprite uses.
         * @param pixmapData The pixmap to use
         * @param tileIndex  The index of the active tile
         */
        void set(const PixmapData* pixmapData, uint16_t tileIndex = 0);

        /**
         * prepare to render the next line
         * @param ry The y position in local coordinates
         */
        void beginLine(int16_t ry) override;

        /**
         * Read a pixel from the sprite
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

        /**
         * Read a run of pixels from the sprite
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The ARGB pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

    protected:
        /**
         * @brief Set how the tile is drawn, and the global bounds, from the global matrix
         *
         * If the matrix is a rotation by a multiple of 90 degrees with a scale of
         * 1 or -1 in each direction, its values are made exact, so that the bounds
         * hold exactly the pixels of the tile. For any other matrix the bounds hold
         * the pixels whose centres can be in the transformed tile.
         */
        void _transformed() override;

        /**
         * Set the orientation to that of a tile that is not turned or flipped
         */
        void _resetOrientation();

        /**
         * How the tile is drawn, chosen by _transformed from the global matrix
         */
        enum class DrawMode : uint8_t {
            rightAngles,    ///< A rotation by a multiple of 90 degrees with a scale of 1 or -1: steps of whole pixels in the data
            scaled,         ///< A scale without rotation: each line of the display shows one row of the tile
            affine,         ///< Any other matrix: each line of the display crosses rows of the tile
            bilinear,       ///< Any matrix that is not at right angles, with Sampling::bilinear or Sampling::bilinearFine
            nothing,        ///< The matrix cannot be drawn (see the description of the class)
        };

        /**
         * How the tile is drawn
         */
        DrawMode _drawMode = DrawMode::rightAngles;

        /**
         * Offset in the tile, in pixels, of the pixel that is drawn at the top left of the bounds (DrawMode::rightAngles)
         */
        int32_t _dataStart = 0;

        /**
         * Change of the offset in the tile for each pixel to the right on the display (DrawMode::rightAngles)
         */
        int32_t _dataStepX = 1;

        /**
         * Change of the offset in the tile for each line down on the display (DrawMode::rightAngles)
         */
        int32_t _dataStepY = 0;

        /**
         * The positions in the tile of the pixels of the bounds (DrawMode::scaled and
         * affine). For DrawMode::bilinear the positions are those of
         * Pixmap::getPixelsBilinear: half a pixel of the tile less, plus 1
         */
        AffineSpan _span;

        /**
         * How the tile is read when it is scaled or turned
         */
        Sampling _sampling = Sampling::bilinear;

        /**
         * The first pixel of the line of _span whose 4 pixels of the tile are all inside the tile (DrawMode::bilinear)
         */
        int32_t _insideFirst = 0;

        /**
         * The last pixel of the line of _span whose 4 pixels of the tile are all
         * inside the tile. It is before _insideFirst if there is none (DrawMode::bilinear)
         */
        int32_t _insideLast = -1;

        /**
         * @brief Set _span, _insideFirst and _insideLast for a line (DrawMode::bilinear)
         * @param ry The line, from the top of the bounds
         */
        void _setLine(int32_t ry);

    };

    /**
     * @brief The order in which a LayeredSprite animation shows its frames
     */
    typedef enum {
        Forward = 0,    ///< First frame to last frame, then the first frame again
        Reverse = 1,    ///< Last frame to first frame, then the last frame again
        PingPong = 2,   ///< First frame to last frame, then back to the first frame, repeatedly
        PingPongReverse = 3, ///< Last frame to first frame, then back to the last frame, repeatedly
    } AnimationDirection;

    /**
     * @brief One reusable image of a LayeredSprite.
     * A layer of a frame draws a part at a position and orientation.
     */
    struct SpritePart {
        uint16_t width;                         ///< Width of the part in pixels
        uint16_t height;                        ///< Height of the part in pixels
        const uint8_t* partData;                ///< Pixel data (palette indexes)
    };

    /**
     * @brief One layer of a LayeredSprite frame.
     * A layer draws one part at a position and orientation.
     */
    struct SpriteLayer {
        uint8_t partIndex;                      ///< The index of the part in this layer
        uint8_t orientation;                    ///< Orientation of the part (Transform flags)
        int16_t x;                              ///< X coordinate of the part in this layer
        int16_t y;                              ///< Y coordinate of the part in this layer
        uint32_t start;                         ///< The index into the part data to start drawing from (depends on orientation)
        int16_t strideX;                        ///< The change of the data index for each pixel in x (depends on orientation)
        int16_t strideY;                        ///< The change of the data index for each pixel in y (depends on orientation)
    };

    /**
     * @brief One frame of a LayeredSprite animation.
     * A frame is a list of layers that is shown for a duration.
     */
    struct SpriteFrame {
        float_t duration;                       ///< Time that the frame is shown, in seconds
        uint8_t layerCount;                     ///< Number of layers
        const SpriteLayer* layerData;    ///< Layer structs, drawn from the first to the last
    };

    /**
     * @brief One animation of a LayeredSprite: a list of frames and the direction to play them in
     */
    struct SpriteAnim {
        uint8_t direction;                      ///< The order of the frames (an AnimationDirection value)
        uint8_t repeats;                        ///< Number of passes through the frames in one direction (0=infinite)
        float_t anchorX;                        ///< X coordinate of the anchor of the animation, from the left of the sprite. A LayeredSprite uses the anchor as its origin
        float_t anchorY;                        ///< Y coordinate of the anchor of the animation, from the top of the sprite. (0, 0), the top left, is an animation without an anchor of its own
        uint8_t frameCount;                     ///< Number of frames
        const SpriteFrame* frameData;    ///< Frame structs
    };

    /**
     * @brief The data of a LayeredSprite: its palette, parts and animations.
     * The data is usually `const` data in a generated header.
     */
    struct LayeredSpriteData {
        uint8_t paletteCount;                   ///< Number of palette entries minus 1 (0-255 for 1 to 256 entries), as in a Pixmap
        const color8888* paletteData;           ///< Palette entries (ARGB colors), paletteCount + 1 of them
        uint8_t partCount;                      ///< Number of parts
        const SpritePart* partData;          ///< Part structs
        uint8_t animCount;                      ///< Number of animations
        const SpriteAnim* animData;          ///< Animation structs
        const int8_t* animNames;                ///< Animation name data. For each animation: one byte with the length, then the characters of the name
        uint16_t width;                         ///< Width of the sprite in pixels
        uint16_t height;                        ///< Height of the sprite in pixels
    };

    /**
     * @brief A display object that plays a layered animation made of reusable parts.
     * The parts, frames and animations are in a LayeredSpriteData.
     *
     * An animation plays the number of passes in SpriteAnim::repeats. A pass shows
     * each frame once, in one direction: PingPong with 2 repeats goes to the last
     * frame and back to the first. The sprite then stays on the last frame that it
     * showed, and isFinished() is true:
     *
     * The sprite is drawn with the transform of the display object, as a Sprite
     * is: any `rotation` and any `scale`, and the transforms of the parents count
     * as well. A negative scale flips the sprite: `scale(-1, 1)` horizontally,
     * `scale(1, -1)` vertically. The sprite turns, scales and flips around its
     * origin. Each pixel of the display takes the color of the one pixel of the
     * sprite that its centre is in (nearest neighbour sampling). A rotation by a
     * multiple of 90 degrees with a scale of 1 or -1 in each direction is drawn
     * fastest. A sprite whose scale is 0 in either direction, or so small that
     * one pixel of the display covers more than 16000 pixels of the sprite, draws
     * nothing.
     *
     * The origin of the sprite is the anchor of its active animation
     * (SpriteAnim::anchorX and anchorY): a point of the sprite, for example
     * between the feet of a character. The sprite is placed by this point, so
     * `x()` and `y()` are the position of the anchor in the parent, and when the
     * animation changes to one with another anchor, the anchor stays at that
     * position and the picture moves. An animation whose anchor is (0, 0) has
     * its origin at the top left, as any display object has by default. A sketch
     * that sets the origin itself (`origin()`, `originX()`, `originY()`) keeps
     * that origin when the animation changes, until it calls `anchorOrigin(true)`.
     *
     * @code
     * // Play an animation, then go back to another one
     * ninja->animation(scratch);
     * // and in loop()
     * if (ninja->isFinished()) ninja->animation(stand);
     * @endcode
     */
    class LayeredSprite : public DisplayObject, public MemoryPool<LayeredSprite> {
    public:
        /**
         * @brief Construct a new Layered Sprite object
         * The data is usually stored in flashmem
         * @param data The data for the sprite
         * @param animation The index of the active animation
         * @param start True if the animation should start immediately from the beginning
         */
        static LayeredSprite* Create(const LayeredSpriteData* data, uint8_t animation = 0, bool start = false);

        /**
         * @brief Reset the layered sprite back to defaults
         */
        void reset() override;

        /**
         * Update the display object.
         * @param	dt 			    Time since last update in seconds
         * @param   isRenderUpdate  True if this update is during the render phase, false otherwise
         */
        void update(float_t dt, boolean isRenderUpdate = false) override;

        /**
         * Set the data and the animation that the sprite uses.
         * @param data 	    The layered sprite data to use
         * @param animation The index of the active animation
         * @param start     True if the animation should start immediately from the beginning
         */
        void set(const LayeredSpriteData* data, uint8_t animation = 0, bool start = false);

        /**
         * @brief Set the active animation and go to its start
         *
         * The number of repeats is the one in the data of the animation. A sprite
         * that is paused stays paused. The origin becomes the anchor of the
         * animation, unless the sketch has set the origin itself.
         *
         * @param index The index of the animation. The sprite draws nothing if there is no such animation
         */
        void animation(int index);

        /**
         * @brief Set the origin x coordinate within the sprite
         *
         * From this call on the sprite keeps the origin that the sketch sets, and no
         * longer uses the anchor of its animations (see anchorOrigin).
         *
         * @param value The origin x coordinate
         */
        void originX(float_t value) override;

        /**
         * @brief Set the origin y coordinate within the sprite
         *
         * From this call on the sprite keeps the origin that the sketch sets, and no
         * longer uses the anchor of its animations (see anchorOrigin).
         *
         * @param value The origin y coordinate
         */
        void originY(float_t value) override;

        /**
         * @brief Set the origin within the sprite to a predefined position
         *
         * From this call on the sprite keeps the origin that the sketch sets, and no
         * longer uses the anchor of its animations (see anchorOrigin).
         *
         * @param position   The position of the origin
         * @param roundToInt If true, rounds the x and y coordinates down to whole numbers
         */
        void origin(OriginType position, bool roundToInt = false) override;

        // The functions of DisplayObject that read the origin
        using DisplayObject::originX;
        using DisplayObject::originY;

        /**
         * @brief Set whether the origin of the sprite is the anchor of its active animation
         *
         * It is by default, until the sketch sets the origin itself.
         *
         * @param use True to set the origin to the anchor of the active animation now and
         *            at each change of the animation. False to keep the origin as it is
         */
        void anchorOrigin(bool use);

        /**
         * @brief Check whether the origin of the sprite is the anchor of its active animation
         * @return True if it is. False after the sketch has set the origin itself
         */
        bool anchorOrigin();

        /**
         * @brief Set the active animation and go to its start
         *
         * The animation does not change if the name is not found.
         *
         * @param name The animation name
         * @return int The index of the animation, or -1 if the name is not found
         */
        int animation(const char* name);

        /**
         * @brief Go to a time in the animation
         *
         * Goes to the first frame of the animation and then moves forward by the
         * time, which can finish it. seek(0) starts the animation again, also after it
         * has finished.
         *
         * @param time The time from the start of the animation, in seconds
         */
        void seek(float_t time = 0);

        /**
         * @brief Move the animation forward from where it is now
         *
         * update calls this for every render while the sprite is playing. It does
         * nothing after the animation has finished.
         *
         * @param dt The time to move forward by, in seconds
         */
        void advance(float_t dt);

        /**
         * @brief Pause the animation at the current position
         */
        void pause();

        /**
         * @brief Resume the animation from the current position
         *
         * An animation that has finished is not played again: use seek(0) for that.
         */
        void resume();

        /**
         * @brief Get the number of passes that the animation plays
         * @return The number of passes, or 0 if the animation loops forever
         */
        uint8_t repeats();

        /**
         * @brief Set the number of passes that the animation plays
         *
         * This replaces the number in the data until the next call of animation(). If
         * that many passes have already been played, the animation finishes at the end
         * of the current pass. Passes that were played while the number was 0 are not
         * counted. An animation that has finished is not started again.
         *
         * @param count The number of passes, or 0 to loop forever
         */
        void repeats(uint8_t count);

        /**
         * @brief Check if the animation has played all of its passes
         *
         * It has finished when the last frame has been shown for its full duration.
         *
         * @return True from then until animation() or seek() is called
         */
        bool isFinished();

        /**
         * prepare to render the next line
         * @param ry The y position in local coordinates
         */
        void beginLine(int16_t ry) override;

        /**
         * Read a pixel from the sprite
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

        /**
         * Read a run of pixels from the sprite
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The ARGB pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

        /**
         * @brief Get the index of the animation by name
         * String comparison is slow. Use it once and cache the index.
         * @param name The whole name of the animation, with the same upper and lower case letters
         * @return int The index, or -1 if there is no animation with this name
         */
        int animationIndex(const char* name);

    protected:
        /**
         * @brief Set how the sprite is drawn, and the global bounds, from the global matrix
         *
         * If the matrix is a rotation by a multiple of 90 degrees with a scale of
         * 1 or -1 in each direction, its values are made exact, so that the bounds
         * hold exactly the pixels of the sprite. For any other matrix the bounds
         * hold the pixels whose centres can be in the transformed sprite.
         */
        void _transformed() override;

        /**
         * @brief How the sprite is drawn, chosen by _transformed from the global matrix
         */
        enum class DrawMode : uint8_t {
            rightAngles,    ///< A rotation by a multiple of 90 degrees with a scale of 1 or -1: one of the 8 orientations
            affine,         ///< Any other matrix: the position in the sprite is stepped in fixed point
            nothing,        ///< The matrix cannot be drawn (see the description of the class)
        };

        /**
         * @brief How the sprite is drawn
         */
        DrawMode _drawMode = DrawMode::rightAngles;

        /**
         * @brief The positions in the sprite of the pixels of the bounds (DrawMode::affine)
         */
        AffineSpan _span;

        /**
         * @brief The number of the orientation, 0 to 7, set by _transformed
         *
         * Bit 2 is set if the sprite is turned on its side (by 90 or 270 degrees).
         * Bits 0 and 1 are the signs of the two values of the matrix that are not 0.
         * 0 is a sprite that is not turned or flipped.
         */
        uint8_t _orientation = 0;

        /**
         * @brief The x position in the sprite of the pixel that is drawn at the top left of the bounds
         */
        int16_t _startU = 0;

        /**
         * @brief The y position in the sprite of the pixel that is drawn at the top left of the bounds
         */
        int16_t _startV = 0;

        /**
         * @brief The sprite data
         */
        const LayeredSpriteData* _data = nullptr;

        /**
         * @brief The active animation
         */
        const SpriteAnim* _anim = nullptr;
        /**
         * @brief The current advance direction. True if the frame index is increasing
         */
        bool _animForward = true;

        /**
         * @brief The active frame
         */
        const SpriteFrame* _frame = nullptr;
        /**
         * @brief The index of the active frame in the active animation
         */
        uint8_t _frameIndex = 0;
        /**
         * @brief The time that the active frame has been shown, in seconds
         */
        float_t _framePos = 0;

        /**
         * @brief Flag to indicate whether the animation is playing. It stays true when the animation finishes
         */
        bool _playing = false;

        /**
         * @brief The number of passes to play, or 0 to loop forever
         */
        uint8_t _repeats = 0;
        /**
         * @brief The number of passes that have been played. Not counted while _repeats is 0
         */
        uint8_t _passes = 0;
        /**
         * @brief True if all passes have been played
         */
        bool _finished = false;

        /**
         * @brief True while the origin is the anchor of the active animation
         *
         * It is not changed by reset(), so new data keeps the choice of the sketch.
         */
        bool _anchorOrigin = true;

        /**
         * @brief Set the origin to the anchor of the active animation, if the anchor is in use
         */
        void _applyAnchor();

        /**
         * @brief Go to the first frame of the active animation and start the count of passes again
         *
         * Redraws the sprite if the frame changes.
         */
        void _rewind();
    };

} // namespace craft
