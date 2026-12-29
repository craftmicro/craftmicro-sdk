#include "../Input.h"

namespace craft {

    Input::Input(Messenger* messenger) {
        _messenger = messenger;
    }

    Input::~Input() {
        unmapAll();
        while (_devices) {
            DeviceNode* next = _devices->next;
            delete _devices;
            _devices = next;
        }
    }

    InputDevice* Input::addDevice(InputDevice* device, bool mapStandardEvents) {
        if (!device) return device;
        // Keep the order in which the devices were added
        DeviceNode** link = &_devices;
        while (*link) {
            if ((*link)->device == device) return device;
            link = &(*link)->next;
        }
        DeviceNode* node = new DeviceNode();
        node->device = device;
        node->next = 0;
        *link = node;
        device->begin();
        if (mapStandardEvents) device->mapStandardEvents(this);
        return device;
    }

    void Input::removeDevice(InputDevice* device) {
        if (!device) return;
        for (InputAxis* a = _axes; a; a = a->next()) _removeSources(a->sources, device);
        for (InputMotion* m = _motions; m; m = m->next()) _removeSources(m->sources, device);
        for (InputButton* b = _buttons; b; b = b->next()) {
            _removeSources(b->sources, device);
            _updateIsKey(b);
        }
        DeviceNode** link = &_devices;
        while (*link) {
            DeviceNode* node = *link;
            if (node->device == device) {
                *link = node->next;
                delete node;
                return;
            }
            link = &node->next;
        }
    }

    bool Input::mapAxis(uint8_t id, InputDevice* device, uint8_t output) {
        if ((id == 255) || !device) return false;
        InputAxis* a = _findAxis(id, true);
        _addSource(a->sources, device, output);
        // A first value, so that the axis can be read before the first update
        a->raw = _readAxis(a);
        return true;
    }

    bool Input::mapMotion(uint8_t id, InputDevice* device, uint8_t output) {
        if ((id == 255) || !device) return false;
        _addSource(_findMotion(id, true)->sources, device, output);
        return true;
    }

    bool Input::mapButton(uint8_t id, InputDevice* device, uint8_t output) {
        if ((id == 255) || !device) return false;
        InputButton* b = _findButton(id, true);
        _addSource(b->sources, device, output);
        _updateIsKey(b);
        return true;
    }

    uint8_t Input::unusedButton() {
        for (uint8_t id = 254; id != 255; id--) {
            InputButton* b = _findButton(id, false);
            if (!b || (!b->sources && !b->events)) return id;
        }
        return 255;
    }

    uint8_t Input::unusedAxis() {
        for (uint8_t id = 254; id != 255; id--) {
            InputAxis* a = _findAxis(id, false);
            if (!a || (!a->sources && !a->events)) return id;
        }
        return 255;
    }

    uint8_t Input::unusedMotion() {
        for (uint8_t id = 254; id != 255; id--) {
            InputMotion* m = _findMotion(id, false);
            if (!m || (!m->sources && !m->events)) return id;
        }
        return 255;
    }

    void Input::unmapAxis(uint8_t id) {
        InputAxis* a = _findAxis(id, false);
        if (a) _removeSources(a->sources, 0);
    }

    void Input::unmapMotion(uint8_t id) {
        InputMotion* m = _findMotion(id, false);
        if (m) _removeSources(m->sources, 0);
    }

    void Input::unmapButton(uint8_t id) {
        InputButton* b = _findButton(id, false);
        if (!b) return;
        _removeSources(b->sources, 0);
        _updateIsKey(b);
    }

    bool Input::mapEvent(uint8_t buttonId, ClickType clickType, uint32_t event) {
        if (buttonId == 255) return false;
        _addEvent(_findButton(buttonId, true)->events, clickType, event);
        return true;
    }

    void Input::unmapEvent(uint8_t buttonId, ClickType clickType) {
        InputButton* b = _findButton(buttonId, false);
        if (b) _removeEvents(b->events, clickType);
    }

    bool Input::mapAxisEvent(uint8_t axisId, MoveType moveType, uint32_t event, float_t threshold, float_t repeatPeriod, float_t firstRepeatPeriod) {
        if (axisId == 255) return false;
        _addAxisEvent(_findAxis(axisId, true)->events, moveType, event, threshold);
        if (repeatPeriod > 0) axisEventRepeat(axisId, repeatPeriod, firstRepeatPeriod);
        return true;
    }

    void Input::unmapAxisEvent(uint8_t axisId, MoveType moveType) {
        InputAxis* a = _findAxis(axisId, false);
        if (a) _removeAxisEvents(a->events, moveType);
    }

    void Input::axisEventRepeat(uint8_t axisId, float_t repeatPeriod, float_t firstRepeatPeriod) {
        if (axisId == 255) return;
        InputAxis* a = _findAxis(axisId, true);
        a->repeatPeriod = (repeatPeriod > 0) ? repeatPeriod : 0;
        a->firstRepeatPeriod = (firstRepeatPeriod > 0) ? firstRepeatPeriod : a->repeatPeriod;
    }

    bool Input::mapMotionEvent(uint8_t motionId, MoveType moveType, uint32_t event, int32_t counts) {
        if (motionId == 255) return false;
        if ((moveType != MoveType::move) && (moveType != MoveType::move_positive) && (moveType != MoveType::move_negative)) return false;
        InputMotion* m = _findMotion(motionId, true);
        InputMotionEventMap* im = new InputMotionEventMap();
        im->moveType = moveType;
        im->event = event;
        im->counts = (counts < 1) ? 1 : counts;
        im->moved = 0;
        im->next = 0;
        // Add at the end, so that the events of one update are sent in the order in which they were mapped
        InputMotionEventMap** link = &m->events;
        while (*link) link = &(*link)->next;
        *link = im;
        return true;
    }

    void Input::unmapMotionEvent(uint8_t motionId, MoveType moveType) {
        InputMotion* m = _findMotion(motionId, false);
        if (m) _removeMotionEvents(m->events, moveType);
    }

    void Input::_removeMotionEvents(InputMotionEventMap*& list, MoveType moveType) {
        InputMotionEventMap** link = &list;
        while (*link) {
            InputMotionEventMap* im = *link;
            if ((moveType == MoveType::none) || (im->moveType == moveType)) {
                *link = im->next;
                delete im;
            }
            else link = &im->next;
        }
    }

    void Input::unmapAll() {
        // Delete every axis, motion input and button with its mappings
        while (_axes) {
            InputAxis* a = _axes;
            _axes = a->next();
            _removeSources(a->sources, 0);
            _removeAxisEvents(a->events, MoveType::none);
            delete a;
        }
        while (_motions) {
            InputMotion* m = _motions;
            _motions = m->next();
            _removeSources(m->sources, 0);
            _removeMotionEvents(m->events, MoveType::none);
            delete m;
        }
        while (_buttons) {
            InputButton* b = _buttons;
            _buttons = b->next();
            _removeSources(b->sources, 0);
            _removeEvents(b->events, ClickType::none);
            delete b;
        }
    }

    InputAxis* Input::_findAxis(uint8_t id, bool create) {
        for (InputAxis* a = _axes; a; a = a->next()) {
            if (a->id == id) return a;
        }
        if (!create) return 0;
        InputAxis* a = new InputAxis();
        a->id = id;
        if (_axes) _axes->before(a);
        _axes = a;
        return a;
    }

    InputMotion* Input::_findMotion(uint8_t id, bool create) {
        for (InputMotion* m = _motions; m; m = m->next()) {
            if (m->id == id) return m;
        }
        if (!create) return 0;
        InputMotion* m = new InputMotion();
        m->id = id;
        if (_motions) _motions->before(m);
        _motions = m;
        return m;
    }

    InputButton* Input::_findButton(uint8_t id, bool create) {
        for (InputButton* b = _buttons; b; b = b->next()) {
            if (b->id == id) return b;
        }
        if (!create) return 0;
        InputButton* b = new InputButton();
        b->id = id;
        if (_buttons) _buttons->before(b);
        _buttons = b;
        return b;
    }

    float_t Input::axis(uint8_t id) {
        InputAxis* a = _findAxis(id, false);
        return a ? _axisValue(a) : 0;
    }

    int16_t Input::axisRaw(uint8_t id) {
        InputAxis* a = _findAxis(id, false);
        return a ? a->raw : 0;
    }

    int32_t Input::motion(uint8_t id, bool clear) {
        InputMotion* m = _findMotion(id, false);
        if (!m) return 0;
        int32_t counts = m->counts;
        if (clear) m->counts = 0;
        return counts;
    }

    void Input::clearMotion(uint8_t id) {
        InputMotion* m = _findMotion(id, false);
        if (m) m->counts = 0;
    }

    bool Input::button(uint8_t id) {
        InputButton* b = _findButton(id, false);
        return b ? b->down : false;
    }

    bool Input::active() {
        return _active;
    }

    void Input::active(bool state) {
        _active = state;
    }

    void Input::update(float_t dt) {
        // Read the hardware
        for (DeviceNode* node = _devices; node; node = node->next) node->device->update(dt);

        // Buttons
        for (InputButton* b = _buttons; b; b = b->next()) {
            if (!b->sources) continue;
            bool down = false;
            for (InputSource* s = b->sources; s; s = s->next) {
                if (s->device->button(s->output)) {
                    down = true;
                    break;
                }
            }
            if (b->key) {
                // A key: the device has debounced it. Send 'down' and then 'click' when
                // it goes down, and 'up' when it comes up
                if (down == b->down) continue;
                b->down = down;
                if (!_active) continue;
                if (down) {
                    for (InputEventMap* im = b->events; im; im = im->next) {
                        if (im->clickType == ClickType::down) _messenger->sendMessage(im->event);
                    }
                }
                ClickType second = down ? ClickType::click : ClickType::up;
                for (InputEventMap* im = b->events; im; im = im->next) {
                    if (im->clickType == second) _messenger->sendMessage(im->event);
                }
                continue;
            }
            ClickType type = _updateButton(b, down, dt);
            if (type == ClickType::none) continue;

            // These actions end with the button up, so they also send the 'up' events
            bool alsoUp = (type == ClickType::press) || (type == ClickType::click_press) || (type == ClickType::dbl_click);
            if (type == ClickType::down) b->down = true;
            else if (alsoUp || (type == ClickType::up)) b->down = false;

            if (!_active) continue;
            for (InputEventMap* im = b->events; im; im = im->next) {
                if (im->clickType == type) _messenger->sendMessage(im->event);
                if (alsoUp && (im->clickType == ClickType::up)) _messenger->sendMessage(im->event);
            }
        }

        // Axes
        for (InputAxis* a = _axes; a; a = a->next()) {
            if (!a->sources) continue;
            a->raw = _readAxis(a);
            if (!a->events) continue;
            float_t v = _axisValue(a);
            for (InputAxisEventMap* im = a->events; im; im = im->next) {
                // The distance past the centre in the direction of this mapping
                float_t d;
                if (im->moveType == MoveType::move_positive) d = v;
                else if (im->moveType == MoveType::move_negative) d = -v;
                else d = (v < 0) ? -v : v;
                bool wasPast = im->past;
                if (!wasPast && (d >= im->threshold)) im->past = true;
                else if (wasPast && (d < im->threshold * 0.8f)) im->past = false;
                bool isRelease = (im->moveType == MoveType::release);
                if (im->past != wasPast) {
                    // 'release' is sent on the return, the others when the threshold is passed
                    im->repeatTime = a->firstRepeatPeriod;
                    if (_active && (isRelease != im->past)) _messenger->sendMessage(im->event);
                }
                else if (im->past && !isRelease && (a->repeatPeriod > 0)) {
                    // The axis is held past the threshold: repeat the event
                    im->repeatTime -= dt;
                    if (im->repeatTime <= 0) {
                        // After an update longer than the period, do not send the repeats that were missed
                        im->repeatTime += a->repeatPeriod;
                        if (im->repeatTime <= 0) im->repeatTime = a->repeatPeriod;
                        if (_active) _messenger->sendMessage(im->event);
                    }
                }
            }
        }

        // Motion: add what the devices counted since the previous update
        for (InputMotion* m = _motions; m; m = m->next()) {
            int32_t moved = 0;
            for (InputSource* s = m->sources; s; s = s->next) moved += s->device->motion(s->output);
            m->counts += moved;

            // Events: one for every 'counts' moved in the direction of the mapping
            for (InputMotionEventMap* im = m->events; im; im = im->next) {
                if (!_active) {
                    // Movement while not active is not kept, so that no events are sent for it later
                    im->moved = 0;
                    continue;
                }
                if (im->moveType == MoveType::move) {
                    // Either direction: 'moved' is positive or negative
                    im->moved += moved;
                    while (im->moved >= im->counts) {
                        im->moved -= im->counts;
                        _messenger->sendMessage(im->event);
                    }
                    while (im->moved <= -im->counts) {
                        im->moved += im->counts;
                        _messenger->sendMessage(im->event);
                    }
                    continue;
                }
                // One direction: movement the other way takes away what was kept, down to zero
                im->moved += (im->moveType == MoveType::move_positive) ? moved : -moved;
                if (im->moved < 0) im->moved = 0;
                while (im->moved >= im->counts) {
                    im->moved -= im->counts;
                    _messenger->sendMessage(im->event);
                }
            }
        }
    }

    void Input::_updateIsKey(InputButton* b) {
        bool wasKey = b->key;
        b->key = (b->sources != 0);
        for (InputSource* s = b->sources; s; s = s->next) {
            if (!s->device->buttonIsKey(s->output)) {
                b->key = false;
                break;
            }
        }
        if (b->key == wasKey) return;
        // Start again from a released button
        b->state = ButtonState::psRest;
        b->time = 0;
        b->down = false;
    }

    void Input::_addSource(InputSource*& list, InputDevice* device, uint8_t output) {
        // Add at the end, so that the first one mapped stays the first
        InputSource** link = &list;
        while (*link) {
            if (((*link)->device == device) && ((*link)->output == output)) return;
            link = &(*link)->next;
        }
        InputSource* s = new InputSource();
        s->device = device;
        s->output = output;
        s->next = 0;
        *link = s;
    }

    void Input::_removeSources(InputSource*& list, InputDevice* device) {
        InputSource** link = &list;
        while (*link) {
            InputSource* s = *link;
            if (!device || (s->device == device)) {
                *link = s->next;
                delete s;
            }
            else {
                link = &s->next;
            }
        }
    }

    void Input::_removeEvents(InputEventMap*& list, ClickType clickType) {
        InputEventMap** link = &list;
        while (*link) {
            InputEventMap* im = *link;
            if ((clickType == ClickType::none) || (im->clickType == clickType)) {
                *link = im->next;
                delete im;
            }
            else {
                link = &im->next;
            }
        }
    }

    void Input::_addEvent(InputEventMap*& list, ClickType clickType, uint32_t event) {
        _removeEvents(list, clickType);
        InputEventMap* im = new InputEventMap();
        im->clickType = clickType;
        im->event = event;
        im->next = list;
        list = im;
    }

    void Input::_removeAxisEvents(InputAxisEventMap*& list, MoveType moveType) {
        InputAxisEventMap** link = &list;
        while (*link) {
            InputAxisEventMap* im = *link;
            if ((moveType == MoveType::none) || (im->moveType == moveType)) {
                *link = im->next;
                delete im;
            }
            else {
                link = &im->next;
            }
        }
    }

    void Input::_addAxisEvent(InputAxisEventMap*& list, MoveType moveType, uint32_t event, float_t threshold) {
        _removeAxisEvents(list, moveType);
        InputAxisEventMap* im = new InputAxisEventMap();
        im->moveType = moveType;
        im->event = event;
        im->threshold = threshold;
        im->repeatTime = 0;
        im->past = false;
        im->next = list;
        list = im;
    }

    int16_t Input::_readAxis(InputAxis* a) {
        int16_t best = a->raw;
        int32_t bestDistance = -1;
        for (InputSource* s = a->sources; s; s = s->next) {
            int16_t r = s->device->axisRaw(s->output);
            int32_t distance = (r < 0) ? -(int32_t)r : r;
            if (distance > bestDistance) {
                bestDistance = distance;
                best = r;
            }
        }
        return best;
    }

    float_t Input::_axisValue(InputAxis* a) {
        // A device may return -32768, which is one step past the end
        if (a->raw < -32767) return -1;
        return (float_t)a->raw / 32767.0f;
    }

    ClickType Input::_updateButton(InputButton* b, bool down, float_t dt) {
        ClickType type = ClickType::none;
        switch (b->state) {

            // Button is resting
            case ButtonState::psRest:
                if (down) {
                    b->state = ButtonState::psDown1DB;
                    b->time = 0;
                }
                break;

            // Button debouncing for first push
            case ButtonState::psDown1DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (down) {
                        type = ClickType::down;
                        b->state = ButtonState::psDown1;
                        b->time = 0;
                    }
                    else {
                        b->state = ButtonState::psRest; // cancel
                    }
                }
                break;

            // Button down for first click
            case ButtonState::psDown1:
                b->time += dt;
                if (b->time >= TIME_HOLD) {
                    b->state = ButtonState::psHold;
                    type = ClickType::hold;
                }
                else if (!down) {
                    // Remember how long the button was down, in case the release
                    // is found to be a false reading
                    b->downTime = b->time;
                    b->state = (b->time < TIME_PRESS) ? ButtonState::psUp1DB : ButtonState::psPress1DB;
                    b->time = 0;
                }
                break;

            // Button held
            case ButtonState::psHold:
                if (!down) {
                    b->state = ButtonState::psLastDB;
                    b->time = 0;
                }
                break;

            // Button debouncing for first release
            case ButtonState::psUp1DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (!down) {
                        type = ClickType::up;
                        b->state = ButtonState::psUp1;
                        b->time = 0;
                    }
                    else {
                        // The button is still down, so the release was a false reading.
                        // Continue the press. Going to rest here would send a second
                        // 'down' event with no 'up' event between them
                        b->state = ButtonState::psDown1;
                        b->time += b->downTime;
                    }
                }
                break;

            // Button up after the first click: wait for a second push
            case ButtonState::psUp1:
                b->time += dt;
                if (down) {
                    b->state = ButtonState::psDown2DB;
                    b->time = 0;
                }
                else if (b->time >= TIME_DBLCLICK) {
                    b->state = ButtonState::psRest;
                    type = ClickType::click;
                }
                break;

            // Button debouncing for first press release
            case ButtonState::psPress1DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (!down) {
                        type = ClickType::press;
                        b->state = ButtonState::psRest;
                    }
                    else {
                        // A false reading of a release: continue the press
                        b->state = ButtonState::psDown1;
                        b->time += b->downTime;
                    }
                }
                break;

            // Button debouncing for second push
            case ButtonState::psDown2DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (down) {
                        type = ClickType::down;
                        b->state = ButtonState::psDown2;
                        b->time = 0;
                    }
                    else {
                        b->state = ButtonState::psRest; // cancel
                    }
                }
                break;

            // Button down for second click
            case ButtonState::psDown2:
                b->time += dt;
                if (b->time >= TIME_HOLD) {
                    b->state = ButtonState::psHold;
                    type = ClickType::click_hold;
                }
                else if (!down) {
                    b->downTime = b->time;
                    b->state = (b->time < TIME_PRESS) ? ButtonState::psUp2DB : ButtonState::psPress2DB;
                    b->time = 0;
                }
                break;

            // Button debouncing for second release
            case ButtonState::psUp2DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (!down) {
                        type = ClickType::dbl_click;
                        b->state = ButtonState::psRest;
                    }
                    else {
                        // A false reading of a release: continue the press
                        b->state = ButtonState::psDown2;
                        b->time += b->downTime;
                    }
                }
                break;

            // Button debouncing for second press release
            case ButtonState::psPress2DB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (!down) {
                        type = ClickType::click_press;
                        b->state = ButtonState::psRest;
                    }
                    else {
                        // A false reading of a release: continue the press
                        b->state = ButtonState::psDown2;
                        b->time += b->downTime;
                    }
                }
                break;

            // Button debouncing for return to rest
            case ButtonState::psLastDB:
                b->time += dt;
                if (b->time >= TIME_DEBOUNCE) {
                    if (!down) {
                        type = ClickType::up;
                        b->state = ButtonState::psRest;
                        b->time = 0;
                    }
                }
                break;
        }
        return type;
    }

} // namespace craft
