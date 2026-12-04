#pragma once
#include <optional>
using setup_custom_board_overrides_type=void(*)();
using BoolHook=bool(*)();
inline std::optional<BoolHook> custom_board_syncAcceptToothLoss, custom_board_syncEarlyGapWhileCranking, custom_board_syncGapHardening, custom_board_requireValidatedSync, custom_board_syncByPositionWhileCranking, custom_board_syncGapAnchorCorrection;
inline std::optional<float(*)()> custom_board_vrGapShiftPitch;
template<class F> bool call_board_override(std::optional<F> f){if(f){(*f)();return true;}return false;}
template<class F,class T> auto get_board_override_result(std::optional<F> f,T fallback){return f?(*f)():fallback;}
