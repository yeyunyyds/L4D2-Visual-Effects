#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
python3 scripts/check_module_boundaries.py
for suite in fpb_identity_policy native_targets native_context view_compat fpb_input_trust tank_occlusion free_camera_body_policy free_camera_viewmodel_policy free_camera_activation_policy free_camera_external_policy free_camera_text_policy module_host defaults log_settings first_person_body_config first_person_recovery first_person_body_math first_person_body_parts first_person_body_patch first_person_native_gate_policy first_person_native_visibility first_person_studio_pass_policy first_person_dynamic_alignment first_person_alignment_stability first_person_view_policy first_person_draw_plan entity_transform stretch studio_pose native_menu animation animation_config render_options aim_selection aim_identity entity_policy survivors specials rock_prediction rock_settings tank_model tank_warning tank_sequences tank_animation_layers tank_layer_attack tank_visual tank_cooldown tank_stopwatch; do
  "${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined -Isrc -isystem vendor -isystem vendor/dango "tests/${suite}_test.cpp" -o "build/${suite}_test"
  "./build/${suite}_test"
done

"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined -Isrc -isystem vendor -isystem vendor/dango tests/fpb_test_view_policy_test.cpp -o build/fpb_test_view_policy_test
./build/fpb_test_view_policy_test

"${CXX:-g++}" -std=c++17 -O1 -g -fsanitize=address,undefined -Isrc -isystem vendor -isystem vendor/dango -Ivendor/imgui tests/menu_font_test.cpp vendor/imgui/imgui.cpp vendor/imgui/imgui_draw.cpp vendor/imgui/imgui_tables.cpp vendor/imgui/imgui_widgets.cpp -o build/menu_font_test
./build/menu_font_test
