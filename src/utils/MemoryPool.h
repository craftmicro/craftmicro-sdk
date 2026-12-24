#pragma once

#include <new>
#include "Common.h"

namespace craft {

    /**
     * @brief Base class for memory pooled objects
     *
     * T must be the class that inherits from the pool. Recycling an object destroys it
     * and keeps its memory. The next call to Create constructs a new object in that
     * memory, so a re-used object always starts with default values.
     *
     * Set CRAFTMICRO_OBJECT_REUSE to 0 to release the memory instead of keeping it.
     */
    template <class T> class MemoryPool {
    public:
        /**
         * @brief Destroy the Pool object
         */
        virtual ~MemoryPool() {}

        /**
         * @brief Set all object properties back to defaults ready for re-use
         */
        virtual void reset() {}

        /**
         * Create factory method. Uses memory pool for object re-use.
         */
        static T* Create() {
            if (_pool) {
                void* memory = _pool;
                _pool = _pool->next;
                return ::new (memory) T();
            }
            return new T();
        }

        /**
         * Return this object to the pool
         */
        virtual void recycle() {
            T* obj = static_cast<T*>(this);
            #if CRAFTMICRO_OBJECT_REUSE
            obj->~T();
            _pool = ::new ((void*)obj) FreeBlock{ _pool };
            #else
            delete obj;
            #endif
        }

        /**
         * Frees all unused memory held by the pool
         */
        static void Destroy() {
            while (_pool) {
                void* memory = _pool;
                _pool = _pool->next;
                ::operator delete(memory);
            }
        }

    protected:

        /**
         * @brief Written into the memory of a recycled object to link it to the next one
         */
        struct FreeBlock {
            /**
             * @brief The next recycled block of memory in the pool, or null
             */
            FreeBlock* next;
        };

        /**
         * @brief The first recycled block of memory, or null if the pool is empty
         *
         * There is one pool for each class T.
         */
        static FreeBlock* _pool;

    };

    /** @brief The first recycled block of memory of class T, or null if the pool is empty */
    template <class T>
    typename MemoryPool<T>::FreeBlock* MemoryPool<T>::_pool = nullptr;

} // namespace craft
