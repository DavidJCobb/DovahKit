#include "./form_list_contains.h"
#include "../form_stub.h"
#include "../forms/FormList.h"

namespace dovah {
   extern bool form_list_contains(form_stub& formlist, const form_stub& stub) {
      if (formlist.outbound.find(const_cast<form_stub*>(&stub)) == formlist.outbound.end())
         return false;
      auto loaded = formlist.load().ptr_cast<dovah::loaded_forms::FormList>();
      if (loaded) {
         for (auto& form_use : loaded->contents)
            if (form_use.get_form_stub() == &stub)
               return true;
      }
      return false;
   }
}