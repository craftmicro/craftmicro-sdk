#include "catch.hpp"
#include "display/DisplayList.h"
#include "display/Box.h"
#include "display/filters/TintFilter.h"

using namespace craft;

namespace {
    class Pooled : public MemoryPool<Pooled> {
    public:
        static int alive;
        int value = 7;
        Pooled() { alive++; }
        ~Pooled() { alive--; }
    };
    int Pooled::alive = 0;
}

TEST_CASE("Memory pool") {

    SECTION("Recycled memory is reused, with default values") {
        Pooled* a = Pooled::Create();
        a->value = 99;
        a->recycle();
        REQUIRE(Pooled::alive == 0);
        Pooled* b = Pooled::Create();
        REQUIRE(b == a);
        REQUIRE(b->value == 7);
        REQUIRE(Pooled::alive == 1);
        b->recycle();
        Pooled::Destroy();
        REQUIRE(Pooled::alive == 0);
    }

    SECTION("Recycled list items are not linked") {
        DisplayList* a = DisplayList::Create(nullptr);
        DisplayList* b = DisplayList::Create(nullptr);
        a->after(b);
        a->recycle();
        DisplayList* c = DisplayList::Create(nullptr);
        REQUIRE(c == a);
        REQUIRE(c->next() == nullptr);
        REQUIRE(c->prev() == nullptr);
        c->recycle();
        b->recycle();
    }

    SECTION("Recycled display objects have default values") {
        Box* a = Box::Create(1, 2, 3, 4);
        a->alpha(0.5);
        a->scale(3);
        a->recycle();
        Box* b = Box::Create();
        REQUIRE(b == a);
        REQUIRE(b->alpha() == 1.0f);
        REQUIRE(b->scaleX() == 1.0f);
        REQUIRE(b->x() == 0.0f);
        b->recycle();
    }

    SECTION("Filters are recycled as their own type") {
        TintFilter* f = new TintFilter(0xff0000, 0.5);
        static_cast<MemoryPool<TintFilter>*>(f)->recycle();
        MemoryPool<TintFilter>::Destroy();
    }
}
