#pragma once
// Both backends use the same MHGU NetworkInfo offsets.
static bool public_target570(const uint8_t *info) {
    return rd16(info+NI_ADV_SIZE)>=0xc2 &&
        !(info[NI_NODE_MAX]==2 && info[NI_ADV+0x1c]==0xff) && rd16(info+NI_ADV+0xc0)==0xffff;
}

// ROM overlays, executable patches and Forge hooks survive a load-order
// change. Never continue a public join with any such folder still loaded.
static bool prepare_public570(void) {
    if (mods_loaded(NULL,0)>0) {
        ModEntry entries[MODS_MAX];
        int n=mods_installed(entries,MODS_MAX);
        char err[256]={0};
        bool changed=false;
        for(int k=0;k<n;k++) if(entries[k].on){entries[k].on=false;changed=true;}
        if(changed && !mods_save_order(entries,n,err,sizeof err)){
            LOG("[Xth] Cannot disable mods: %s\n",err);
            overlay_notice("Xth","无法保存模组关闭设置，已取消连接。");
        } else {
            overlay_notice("Xth","模组已设为关闭。请重启游戏后再加入无密码集会所。");
        }
        return false;
    }
    cheats_pause570(true);
    return true;
}
