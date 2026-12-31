#pragma once

#include "display/DisplayObject.h"
#include "data/Pixmap.h"

namespace craft {

    /**
     * Blend modes supported by Sprite
     */
    enum class BlendMode {
        Normal,
        Stamp
    };

    /**
     * Transformations supported by Sprite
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
     * The tile can be flipped and rotated with `transform`, and is drawn
     * with the blend mode in `blendMode`.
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
         * transform for sprite
         */
        Transform transform = Transform::None;

        /**
         * Blend mode for sprite
         */
        BlendMode blendMode = BlendMode::Normal;

        /**
         * Color (used for some blend modes)
         */
        color888 color;

        /**
         * @brief Whether to smooth/anti-alias the sprite when it is rotated
         * Setting this to false results in faster performance. Setting it to true
         * results in a more accurate render.
         */
        bool smoothing = false;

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
         * Read a pixel from the sprite and advance position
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
         * @brief Advance position without calculating pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void skipPixel(int16_t rx, int16_t ry) override;

    protected:
        /**
         * Current offset into the pixel data
         */
        int32_t _dataOffset;

        /**
         * Current setp with each drawn pixel
         */
        int32_t _dataStep;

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
        int16_t anchorX;                        ///< X coordinate of the anchor of the part
        int16_t anchorY;                        ///< Y coordinate of the anchor of the part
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
        float_t anchorX;                        ///< X coordinate of the anchor of the animation
        float_t anchorY;                        ///< Y coordinate of the anchor of the animation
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
        int16_t anchorX;                        ///< X coordinate of the anchor of the sprite
        int16_t anchorY;                        ///< Y coordinate of the anchor of the sprite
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
         * that is paused stays paused.
         *
         * @param index The index of the animation. The sprite draws nothing if there is no such animation
         */
        void animation(int index);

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
        void beginLine(int16_t ry);

        /**
         * Read a pixel from the sprite and advance position
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry);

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
         * @brief Go to the first frame of the active animation and start the count of passes again
         *
         * Redraws the sprite if the frame changes.
         */
        void _rewind();
    };

} // namespace craft
