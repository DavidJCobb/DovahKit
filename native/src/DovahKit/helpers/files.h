/*

This file is provided under the Creative Commons 0 License.
License: <https://creativecommons.org/publicdomain/zero/1.0/legalcode>
Summary: <https://creativecommons.org/publicdomain/zero/1.0/>

One-line summary: This file is public domain or the closest legal equivalent.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

*/
#pragma once
#include <cstddef> // std::uintptr_t
#include <cstdint>
#include <cstdio>
#include <cstring> // std::memcpy

namespace cobb {
   class mapped_file {
      protected:
         void*    _view  = nullptr;
         uint64_t _size  = 0;
         struct {
            uint32_t posix  = 0; // errno
            uint32_t winapi = 0;
         } _error;

      public:
         mapped_file() noexcept {}
         mapped_file(wchar_t const* path) noexcept { this->open(path); }
         ~mapped_file();

         mapped_file(const mapped_file&) = delete;
         mapped_file& operator=(const mapped_file&) = delete;
         mapped_file(mapped_file&&) noexcept;
         mapped_file& operator=(mapped_file&&) noexcept;
         
         constexpr const void* data() const noexcept { return this->_view; }
         constexpr uint64_t size() const noexcept { return this->_size; }
         const void* data_at(std::ptrdiff_t offset) const noexcept { return (const uint8_t*)this->_view + offset; }
         
         void open(wchar_t const* path) noexcept;
         void open(FILE* handle) noexcept;
         
         constexpr operator bool() const noexcept { return !(this->_error.posix || this->_error.winapi) && this->_view != nullptr; }
         constexpr uint32_t get_posix_error() const noexcept { return this->_error.posix; }
         constexpr uint32_t get_winapi_error() const noexcept { return this->_error.winapi; }
        
         uint32_t read_from(uint32_t pos, void* buffer, uint32_t size) const noexcept {
            std::uintptr_t addr = (std::uintptr_t)this->_view + pos;
            std::memcpy(buffer, (void*)addr, size);
            return size;
         }
         uint32_t read_from(uint32_t pos, char* buffer, uint32_t size) const noexcept {
            return this->read_from(pos, (void*)buffer, size);
         }
         template<typename T> uint32_t read_from(uint32_t pos, T& field, uint32_t size) const noexcept {
            std::uintptr_t addr = (std::uintptr_t)this->_view + pos;
            std::memcpy(&field, (void*)addr, size);
            return size;
         }
         template<typename T> uint32_t read_from(uint32_t pos, T& field) const noexcept {
            std::uintptr_t addr = (std::uintptr_t)this->_view + pos;
            std::memcpy(&field, (void*)addr, sizeof(field));
            return sizeof(field);
         }
         
         constexpr bool is_in_bounds(uint32_t offset, uint32_t bytes) const noexcept {
            return ((uint64_t)offset + bytes) < this->_size;
         }

      protected:
         void _open(void* os_handle);
   };
   class file_guard {
      protected:
         FILE* raw = nullptr;
      public:
         file_guard(FILE* r) : raw(r) {};
         ~file_guard() {
            if (this->raw)
               fclose(this->raw);
         }
   };
}