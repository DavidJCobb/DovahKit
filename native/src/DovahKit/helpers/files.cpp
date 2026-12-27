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
#include "files.h"
//
#include "./windows.h"
#include <filesystem>
#include <io.h>
#include <memoryapi.h>
#include <sys/stat.h>

namespace cobb {
   mapped_file::~mapped_file() {
      if (this->_view) {
         UnmapViewOfFile(this->_view);
         this->_view = nullptr;
      }
   }

   mapped_file::mapped_file(mapped_file&& other) noexcept {
      this->_view  = other._view;
      this->_size  = other._size;
      this->_error = other._error;
      other._view  = nullptr;
      other._size  = 0;
      other._error = {};
   }
   mapped_file& mapped_file::operator=(mapped_file&& other) noexcept {
      if (this == &other)
         return *this;
      if (this->_view) {
         UnmapViewOfFile(this->_view);
         this->_view = nullptr;
      }
      this->_view  = other._view;
      this->_size  = other._size;
      this->_error = other._error;
      other._view  = nullptr;
      other._size  = 0;
      other._error = {};
      return *this;
   }

   void mapped_file::open(wchar_t const* path) noexcept {
      if (this->_view) {
         UnmapViewOfFile(this->_view);
         this->_view = nullptr;
      }
      HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
      if (file == INVALID_HANDLE_VALUE) {
         this->_error.winapi = GetLastError();
         return;
      }
      uint64_t size = 0;
      {
         std::error_code ec;
         size = std::filesystem::file_size(path, ec);
         if (ec) { // supposedly an "OS error code"
            this->_error.winapi = ec.value();
            return;
         }
      }
      this->_size = size;
      HANDLE mapped_file = CreateFileMappingW(file, NULL, PAGE_READONLY, (uint32_t)(size >> 0x20), (uint32_t)size, NULL);
      CloseHandle(file);
      if (mapped_file == NULL) {
         this->_error.winapi = GetLastError();
         return;
      }
      this->_view = MapViewOfFile(mapped_file, FILE_MAP_READ, 0, 0, 0);
      if (this->_view == nullptr) {
         this->_error.winapi = GetLastError();
         CloseHandle(mapped_file);
         return;
      }
      CloseHandle(mapped_file);
      this->_error = {};
   }
   void mapped_file::open(FILE* file) noexcept {
      if (this->_view) {
         UnmapViewOfFile(this->_view);
         this->_view = nullptr;
      }
      uint64_t size = 0;
      {
         fpos_t _pos;
         fgetpos(file, &_pos);
         fseek(file, 0, SEEK_END);
         fpos_t _end;
         fgetpos(file, &_end);
         size = _end;
         fseek(file, _pos, SEEK_SET);
      }
      this->_size = size;
      HANDLE mapped_file = CreateFileMappingW((HANDLE)_get_osfhandle(_fileno(file)), NULL, PAGE_READONLY, (uint32_t)(size >> 0x20), (uint32_t)size, NULL);
      if (mapped_file == NULL) {
         this->_error.winapi = GetLastError();
         return;
      }
      this->_view = MapViewOfFile(mapped_file, FILE_MAP_READ, 0, 0, 0);
      if (this->_view == nullptr) {
         this->_error.winapi = GetLastError();
         CloseHandle(mapped_file);
         return;
      }
      CloseHandle(mapped_file);
      this->_error.winapi = 0;
   }
}