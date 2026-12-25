# Cheat di rekompilasi statis: kode CWCheat menambal instruksi MIPS, yang di sini sudah
# menjadi C. Jadi salinan hasil terjemahan (di direktori build) disisipi baris C yang
# setara, tepat sebelum instruksi terkait. Saklarnya ada di game/hooks.c (cheat.ini).
# Argumen tambahan (opsional): pola nama berkas; bawaan ovl_battle_funcs.c.
function(cheat_patch list_var out_dir addr flag code)
    set(pattern "ovl_battle_funcs\\.c$")
    if(ARGC GREATER 5)
        set(pattern "${ARGV5}")
    endif()
    set(found FALSE)
    set(sources ${${list_var}})
    set(anchor "/* ${addr}  ")
    foreach(src ${sources})
        if(NOT src MATCHES "${pattern}")
            continue()
        endif()
        file(READ ${src} text)
        string(FIND "${text}" "${anchor}" at)
        if(at EQUAL -1)
            continue()
        endif()
        string(REPLACE "${anchor}" "{ extern void dsw_regen(uint32_t, uint32_t, int); extern void dsw_regen_ammo(uint32_t, uint32_t, int, int); extern uint32_t dsw_hud_unit; extern uint32_t dsw_exp_kali(uint32_t); extern uint32_t dsw_cam_apply(uint32_t, uint32_t, uint32_t); extern int ${flag}; if (${flag}) { ${code}; } }\n    ${anchor}" text "${text}")
        get_filename_component(base ${src} NAME)
        file(WRITE ${out_dir}/${base} "${text}")
        list(REMOVE_ITEM ${list_var} ${src})
        list(APPEND ${list_var} ${out_dir}/${base})
        set(found TRUE)
    endforeach()
    if(NOT found)
        message(FATAL_ERROR "cheat ${flag}: instruksi ${addr} tidak ditemukan")
    endif()
    set(${list_var} ${${list_var}} PARENT_SCOPE)
endfunction()

# Perbaikan tetap: kotak teks game berkapasitas pas untuk teks Jepang (5 atau 80 huruf).
# Teks Inggris yang lebih panjang meluber dari buffer lalu crash, jadi tiap kapasitas
# ditambah (| 0x80) di konstruktor dasarnya, fungsi 08939744.
function(fix_text_capacity list_var)
    set(sources ${${list_var}})
    set(anchor "/* 0893976C  ")
    foreach(src ${sources})
        file(READ ${src} text)
        string(FIND "${text}" "${anchor}" at)
        if(at EQUAL -1)
            continue()
        endif()
        string(REPLACE "${anchor}" "r_s1 |= 0x80u;\n    ${anchor}" text "${text}")
        get_filename_component(base ${src} NAME)
        file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/textfix/${base} "${text}")
        list(REMOVE_ITEM sources ${src})
        list(APPEND sources ${CMAKE_CURRENT_BINARY_DIR}/textfix/${base})
        set(${list_var} ${sources} PARENT_SCOPE)
        return()
    endforeach()
    message(FATAL_ERROR "perbaikan teks: instruksi 0893976C tidak ditemukan")
endfunction()

# Perbaikan tetap: fungsi 0897589C adalah free() heap milik game. Kalau
# memori objeknya sudah dipakai ulang, panggilan dilewati (game/hooks.c) daripada crash.
function(fix_dead_listener list_var out_dir)
    set(sources ${${list_var}})
    set(old "void psp_func_0897589C(void) { ")
    foreach(src ${sources})
        file(READ ${src} text)
        string(FIND "${text}" "${old}" at)
        if(at EQUAL -1)
            continue()
        endif()
        string(REPLACE "${old}" "extern int dsw_free_ok(void);\n${old}if (!dsw_free_ok()) return; " text "${text}")
        get_filename_component(base ${src} NAME)
        file(WRITE ${out_dir}/${base} "${text}")
        list(REMOVE_ITEM sources ${src})
        list(APPEND sources ${out_dir}/${base})
        set(${list_var} ${sources} PARENT_SCOPE)
        return()
    endforeach()
    message(FATAL_ERROR "perbaikan crash: fungsi 0897589C tidak ditemukan")
endfunction()

# Perintah C tidak boleh memakai ";" (pemisah daftar di CMake): satu pernyataan per baris.
function(apply_cheats list_var out_dir)
    set(s ${${list_var}})
    # DIMATIKAN: membuat game macet saat Battle Start (lihat tools/CATATAN_BUG.md).
    # fix_text_capacity(s)
    fix_dead_listener(s ${out_dir})
    # HUD pemain, regen per detik. LP: sekarang +12, maksimum +8. BP: sekarang +396, maksimum +400.
    cheat_patch(s ${out_dir} 08D568C8 dsw_cheat_lp "dsw_regen(r_a1 + 12, r_a1 + 8, dsw_cheat_lp)")
    cheat_patch(s ${out_dir} 08D5692C dsw_cheat_bp "dsw_regen(r_s5 + 396, r_s5 + 400, dsw_cheat_bp)")
    # Tension disimpan (+924) = maksimum (+928). Berlaku untuk semua unit, seperti kode aslinya.
    cheat_patch(s ${out_dir} 08CEF1A0 dsw_cheat_tension "psp_cpu.f[13] = psp_read_f32(r_a0 + 928)")
    # Ammo: nilai yang disimpan ke +942 dijadikan 0. Berlaku untuk semua unit.
    cheat_patch(s ${out_dir} 08D06494 dsw_cheat_ammo "r_a1 = 0")
    # C Gauge (+920, float, 1000 per bar) unit pemain: regen persen per detik (regen_skill).
    cheat_patch(s ${out_dir} 08D56984 dsw_cheat_skill "dsw_regen(r_s5 + 920, 0, dsw_cheat_skill)")
    # Regen ammo unit pemain: catat unit HUD, lalu di hitungan sisa peluru (s1 = unit, s0 = slot,
    # s2 = isi magasin) kurangi peluru terpakai.
    cheat_patch(s ${out_dir} 08D56984 dsw_cheat_regen_ammo "dsw_hud_unit = r_s5")
    cheat_patch(s ${out_dir} 08CF0260 dsw_cheat_regen_ammo "dsw_regen_ammo(r_s1, r_s0, (int)r_s2, dsw_cheat_regen_ammo)")
    # Bar isi ulang jurus (menu +712, penuh 1200): di 08CA10A4, f12 = pengurangan frame ini.
    # Diperbesar supaya tiap detik tambah pulih regen_cooldown persen.
    cheat_patch(s ${out_dir} 08CA10A4 dsw_cheat_cooldown "psp_cpu.f[12] *= 1.0f + (float)dsw_cheat_cooldown / 5.0f")
    # EXP karakter (08834E14) dan EXP senjata (088350xx), di EBOOT utama: v0 = EXP yang didapat.
    cheat_patch(s ${out_dir} 08834E64 dsw_cheat_exp "r_v0 = dsw_exp_kali(r_v0)" "dsw_funcs_part")
    cheat_patch(s ${out_dir} 08835030 dsw_cheat_exp "r_v0 = dsw_exp_kali(r_v0)" "dsw_funcs_part")
    # Kontrol battle (bukan cheat): pilih mode kamera/target sebelum input battle dibaca (s0 = menu).
    cheat_patch(s ${out_dir} 08CA8868 dsw_cam_mode "r_a0 = dsw_cam_apply(r_s0, r_s5, r_a0)")
    set(${list_var} ${s} PARENT_SCOPE)
endfunction()
