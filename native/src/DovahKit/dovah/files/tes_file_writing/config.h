#pragma once
#include <cstdint>
#include <optional>
#include "../../data/game.h"

namespace dovah::tes_file_writing {
   enum class large_ref_index_policy {
      retain, // do not update WRLD/RNAM; save it unchanged
      remove, // do not save WRLD/RNAM at all
      update, // recompute WRLD/RNAM at save time, and save the updated data
   };

   enum class record_compression_policy {
      never,     // never compress records
      threshold, // compress records that are larger than a certain size
      bethesda,  // mimic Skyrim.esm: compress NAVM, NPC_, any CELL that has TVDT, and any LAND in a compressed CELL, all regardless of the records' sizes
   };

   enum class worldspace_offset_data_policy {
      never,     // never save OFST
      threshold, // save OFST if worldspace has more than a given number of active-file cells
      always,    // always save OFST
   };

   struct write_config {
      record_compression_policy record_compression = record_compression_policy::never;
      uint32_t file_flags     = 0;
      uint16_t record_version = 0; // 0 = same as source file
      uint16_t record_compress_threshold = 0x280; // used if the record compression policy is "threshold"
      union {
         struct {
            uint8_t vc_day;
            uint8_t vc_month;
            uint8_t vc_last_editor;
            uint8_t vc_current_editor;
         };
         uint32_t version_control = 0;
      };
      uint16_t version_control_2 = 0;
      game     output_game       = game::skyrim_classic;
      std::optional<float> use_file_version; // if not set, upgrades the version number only as necessary. if set, save fails if we use features from a newer version

      large_ref_index_policy large_refs = large_ref_index_policy::retain;
      bool override_id_list_includes_dialogue = false; // SSE v1.7+
      struct {
         bool add_flag_when_needed      = false;
         bool remove_flag_when_unneeded = false;
      } persistent_refs;
      struct {
         worldspace_offset_data_policy masters     = worldspace_offset_data_policy::always; // matches CK behavior
         worldspace_offset_data_policy non_masters = worldspace_offset_data_policy::never;  // matches CK behavior
         size_t threshold = 5; // minimum number of active-file cells needed for "threshold" policy
      } worldspace_offset_data;

      static write_config for_skyrim_classic();
      static write_config for_skyrim_special();
      static write_config for_game(dovah::game);
   };

}