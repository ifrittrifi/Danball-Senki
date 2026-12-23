# Cheat di rekompilasi statis: kode CWCheat menambal instruksi MIPS, yang di sini sudah
# menjadi C. Jadi salinan hasil terjemahan (di direktori build) disisipi baris C yang
# setara, tepat sebelum instruksi terkait. Saklarnya ada di game/hooks.c (cheat.ini).
function(cheat_patch list_var out_dir addr flag code)
    set(sources ${${list_var}})
    set(anchor "/* ${addr}  ")
    foreach(src ${sources})
        if(NOT src MATCHES "ovl_battle_funcs\\.c$")
            continue()
        endif()
        file(READ ${src} text)
        string(FIND "${text}" "${anchor}" at)
        if(at EQUAL -1)
            break()
        endif()
        string(REPLACE "${anchor}" "{ extern int ${flag}; if (${flag}) { ${code}; } }\n    ${anchor}" text "${text}")
        get_filename_component(base ${src} NAME)
        file(WRITE ${out_dir}/${base} "${text}")
        list(REMOVE_ITEM sources ${src})
        list(APPEND sources ${out_dir}/${base})
        set(${list_var} ${sources} PARENT_SCOPE)
        return()
    endforeach()
    message(FATAL_ERROR "cheat ${flag}: instruksi ${addr} tidak ada di generated/ovl")
endfunction()

# Perintah C tidak boleh memakai ";" (pemisah daftar di CMake): satu pernyataan per baris.
function(apply_cheats list_var out_dir)
    set(s ${${list_var}})
    # HUD pemain: LP sekarang (+12) = maksimum (+8); BP sekarang (+396) = maksimum (+400).
    cheat_patch(s ${out_dir} 08D568C8 dsw_cheat_lp "psp_write_f32(r_a1 + 12, psp_read_f32(r_a1 + 8))")
    cheat_patch(s ${out_dir} 08D5692C dsw_cheat_bp "psp_write_f32(r_s5 + 396, psp_read_f32(r_s5 + 400))")
    # Tension disimpan (+924) = maksimum (+928). Berlaku untuk semua unit, seperti kode aslinya.
    cheat_patch(s ${out_dir} 08CEF1A0 dsw_cheat_tension "psp_cpu.f[13] = psp_read_f32(r_a0 + 928)")
    # Ammo: nilai yang disimpan ke +942 dijadikan 0. Berlaku untuk semua unit.
    cheat_patch(s ${out_dir} 08D06494 dsw_cheat_ammo "r_a1 = 0")
    set(${list_var} ${s} PARENT_SCOPE)
endfunction()
