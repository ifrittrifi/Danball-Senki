/* dibuat tools/overlays.py */
#include <psprecomp/overlay.h>

void ovl_battle_register(void);
void ovl_fieldcommon_register(void);
void ovl_fieldmenucustomize_register(void);
void ovl_fieldmenu_register(void);
void ovl_field_register(void);
void ovl_gashapon_register(void);
void ovl_shop_register(void);
void ovl_title_register(void);

const psp_ovl_desc psp_ovl_table[] = {
    { "battle", 0x08C65230u, 0x1381B4u, 0x83BA732Du, ovl_battle_register },
    { "fieldcommon", 0x08C65228u, 0xB2A50u, 0x31DEF0A0u, ovl_fieldcommon_register },
    { "fieldmenucustomize", 0x08D504D8u, 0x85460u, 0x8F3E4FD9u, ovl_fieldmenucustomize_register },
    { "fieldmenu", 0x08D504D8u, 0x3F8C0u, 0xF07AD9B0u, ovl_fieldmenu_register },
    { "field", 0x08D17C78u, 0x38860u, 0x3D2D7D7Bu, ovl_field_register },
    { "gashapon", 0x08D17C78u, 0x866Cu, 0xB4BF8CD0u, ovl_gashapon_register },
    { "shop", 0x08D17C78u, 0x7C10Cu, 0xEA46D66Fu, ovl_shop_register },
    { "title", 0x08C65228u, 0x13C60u, 0x856E4CCCu, ovl_title_register },
    { 0, 0, 0, 0, 0 }
};
