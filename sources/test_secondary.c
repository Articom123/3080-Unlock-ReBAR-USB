/* Host-only fixtures for the B850 / 9800X3D boot with an AMD firmware display. */
static EFI_HANDLE screen_handles[2]={(void *)0x201,(void *)0x202};
static UINTN screen_count;
static EFI_GRAPHICS_OUTPUT_PROTOCOL nv_screen;
static EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE nv_mode;
static EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR amd_bar;
static UINT64 amd_path[]={0x0a0341d0000c0102ULL,0x0006010100000000ULL,0x0000000601010801ULL,
    0x8001030000080302ULL,0x000000000004ff7fULL};
static EFI_STATUS EFIAPI secondary_bar(EFI_PCI_IO_PROTOCOL *self,UINT8 bar,UINT64 *supports,void **resources) {
    (void)self;(void)supports;
    if(bar)return EFI_UNSUPPORTED;
    *resources=&amd_bar;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI secondary_locate(EFI_LOCATE_SEARCH_TYPE t,EFI_GUID *g,void *k,UINTN *n,EFI_HANDLE **h) {
    if(!same(g,&gop_guid,16))return uni_locate(t,g,k,n,h);
    *n=screen_count;*h=screen_handles;return *n?EFI_SUCCESS:EFI_NOT_FOUND;
}
static EFI_STATUS EFIAPI secondary_handle(EFI_HANDLE h,EFI_GUID *g,void **out) {
    if(same(g,&pci_guid,16))return uni_handle(h,g,out);
    if(same(g,&dp_guid,16) && h==screen_handles[0]){*out=amd_path;return EFI_SUCCESS;}
    if(!same(g,&gop_guid,16))return EFI_UNSUPPORTED;
    *out=h==screen_handles[0]?&hg:&nv_screen;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI secondary_path(EFI_GUID *g,EFI_DEVICE_PATH_PROTOCOL **p,EFI_HANDLE *owner) {
    if(!same(g,&pci_guid,16) || *p!=(void *)amd_path)return EFI_NOT_FOUND;
    *owner=fake_handles[3];return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI secondary_map(UINTN *size,EFI_MEMORY_DESCRIPTOR *map,UINTN *key,UINTN *stride,UINT32 *version) {
    *size=*stride=sizeof(*map);*version=1;*key=1;
    if(!map)return EFI_BUFFER_TOO_SMALL;
    EFI_MEMORY_DESCRIPTOR d={0};d.Type=EfiBootServicesData;
    d.PhysicalStart=(UINTN)&fake_pci[1]&~4095ULL;d.NumberOfPages=2;
    *map=d;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI secondary_pool(EFI_MEMORY_TYPE type,UINTN size,void **out) {
    static EFI_MEMORY_DESCRIPTOR map[33];
    if(size<=sizeof(pool_bytes))return adapter_pool(type,size,out);
    if(size>sizeof(map))return EFI_OUT_OF_RESOURCES;
    *out=map;return EFI_SUCCESS;
}
/* Model BAR0 separately from the PCI configuration accessors. Model blank
 * BAR1 pages and count any attempts to read them, including on rollback. */
static UINTN mirror_reads,mirror_fault_at;
static BOOLEAN mirror_read_error;
static EFI_STATUS EFIAPI secondary_memory(EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL *self,
    EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL_WIDTH width,UINT64 address,UINTN count,void *buffer) {
    (void)self;
    if(width==EfiPciWidthUint32 && count==MOVE_SAMPLE_WORDS)return fake_sample(address,buffer);
    if(width!=EfiPciWidthUint32 || count!=1 || !(fake_registers[0]&2) || !(fake_registers[1]&2)) {
        ++bad_order;return EFI_DEVICE_ERROR;
    }
    UINT32 value;
    switch(address) {
        case 0xde088014:value=fake_registers[2];break;
        case 0xde088018:value=fake_registers[3];break;
        case 0xde08801c:value=fake_registers[4];break;
        case 0xde088020:value=fake_registers[5];break;
        case 0xde088bbc:value=(fake_registers[9]&0x800)?0xffc00:0x1c00;break;
        case 0xde088bc0:value=fake_registers[10];break;
        default:++bad_order;return EFI_INVALID_PARAMETER;
    }
    if(++mirror_reads==mirror_fault_at) {
        if(mirror_read_error)return EFI_DEVICE_ERROR;
        value^=0x100;
    }
    *(UINT32 *)buffer=value;return EFI_SUCCESS;
}
static void secondary_machine(void) {
    resource_setup(TRUE,TRUE);intel_machine();
    fake_dev_count=4;fake_dev_addr[0]=pci_dev(0,1,1);fake_dev_addr[3]=pci_dev(0x11,0,0);
    put(0,0,0x14db1022);put(0,8,0x06040000);put(0,0x24,0xd1f1c001);put(0,0x28,0xfc);put(0,0x2c,0xfc);
    put(1,0x10,0xde000000);put(1,0x14,0xc000000c);put(1,0x18,0xfc);put(1,0x1c,0xd000000c);
    put(1,0x20,0xfc);put(1,0x24,0xf001);put(1,0x30,0xdf000000);put(2,0x10,0xdf080000);
    put(3,0,0x13c01002);put(3,4,0x00100006);put(3,8,0x030000cb);put(3,0x10,0xe000000c);put(3,0x14,0xfc);
    fake_pci[1]=hp;fake_pci[1].Pci.Read=uni_pci_read;fake_pci[1].GetLocation=uni_location;
    fake_pci[3].Pci.Read=uni_pci_read;fake_pci[3].GetLocation=uni_location;fake_pci[3].GetBarAttributes=secondary_bar;
    screen_count=1;hm.FrameBufferBase=0xfce0000000ULL;hm.FrameBufferSize=0x1fa4000;
    boot_info.HorizontalResolution=3840;boot_info.VerticalResolution=2160;boot_info.PixelsPerScanLine=3840;
    nv_screen=hg;nv_mode=hm;nv_screen.Mode=&nv_mode;nv_mode.FrameBufferBase=MOVE_OLD_BAR1;
    amd_bar.Desc=0x8a;amd_bar.Len=sizeof(amd_bar)-3;amd_bar.AddrRangeMin=hm.FrameBufferBase;amd_bar.AddrLen=256ULL<<20;
    test_bs.LocateHandleBuffer=secondary_locate;test_bs.HandleProtocol=secondary_handle;
    test_bs.LocateDevicePath=secondary_path;test_bs.GetMemoryMap=secondary_map;test_bs.AllocatePool=secondary_pool;
    mirror_reads=0;mirror_fault_at=0;mirror_read_error=FALSE;sample_scenario=5;
    fake_root.Mem.Read=secondary_memory;fake_root.Mem.Write=adapter_write;
    fake_root.PollMem=record_poll;fake_root.CopyMem=record_copy;
}
static BOOLEAN secondary_prepare(void) {
    put(1,0x30,0); /* Expansion ROM disabled at Windows handoff. */
    capture_gop();
    if(!topo_discover() || !gpu_snapshot(before_gpu) || !stock_gpu(before_gpu) ||
       !resize_ready(TRUE,TRUE,TRUE))return FALSE;
    for(UINTN i=0;i<MOVE_REGISTERS;++i)fake_registers[i]=T.orig[i];
    fake_root.Pci.Read=fake_root_read;fake_root.Pci.Write=fake_root_write;
    return TRUE;
}
static int secondary_action(UINT64 base) {
    if(!reserved || base!=allocated_base)return MOVE_UNSAFE;
    return move_transaction(&move_live,base);
}
EXPORT int test_secondary_display_handoff(void) {
    secondary_machine();EFI_GRAPHICS_OUTPUT_PROTOCOL screen=hg;EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE mode=hm;
    EFI_PCI_IO_PROTOCOL amd=fake_pci[3];
    CHECK(secondary_prepare() && T.headless && !T.fb_base && !T.scan);
    CHECK(T.gpu==pci_dev(1,0,0) && T.bridge==pci_dev(0,1,1) && !boot_gop && !boot_fb);
    CHECK(boot_install() && boot_hooks_match() && !memory_writes && !pci_writes);
    move_commit=boot_commit;reserved_action=secondary_action;
    CHECK(allocation_trial(test_self)==ALLOCATION_RETAINED && move_retained && boot_large && reserved);
    CHECK(!sample_calls && mirror_reads==12 && !bad_order && !memory_writes && resize_mask_verified);
    CHECK(mirror_before.status==EFI_SUCCESS && mirror_after.status==EFI_SUCCESS && mirror_restored.status==EFI_NOT_STARTED);
    CHECK(same(&hg,&screen,sizeof(hg)) && same(&hm,&mode,sizeof(hm)) && same(&amd,&fake_pci[3],sizeof(amd)));
    void *resource=NULL;
    CHECK(fake_pci[1].GetBarAttributes(&fake_pci[1],1,NULL,&resource)==EFI_SUCCESS);
    EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *bar=resource;
    CHECK(bar->AddrRangeMin==MOVE_NEW_BAR1 && bar->AddrLen==(1ULL<<35));
    UINT32 after[24];memcpy(after,before_gpu,sizeof(after));
    for(UINTN i=0;i<4;++i)after[5+i]=fake_registers[2+i];
    after[14]=fake_registers[9];after[18]=resize_supported;after[19]=fake_registers[10];
    CHECK(boot_gpu_expected(after) && mirror_reads==18);
    mirror_fault_at=mirror_reads+6;CHECK(!boot_gpu_expected(after));
    ++hm.FrameBufferBase;CHECK(!boot_gpu_expected(after));
    --hm.FrameBufferBase;fake_pci[1].Mem.Read=adapter_native;CHECK(!boot_gpu_expected(after));
    return 0;
}
EXPORT int test_secondary_refuses_unknown_display(void) {
    for(UINTN i=0;i<12;++i) {
        secondary_machine();
        switch(i) {
            case 0:screen_count=0;break;
            case 1:hm.FrameBufferSize=0;break;
            case 2:hm.FrameBufferBase=MOVE_OLD_BAR1-4096;break;
            case 3:hm.FrameBufferBase=MOVE_OLD_BAR3;break;
            case 4:hm.FrameBufferBase=T.old_bar0;break;
            case 5:amd_bar.AddrLen=hm.FrameBufferSize-1;break;
            case 6:put(3,8,0x04030000);break;
            case 7:test_bs.LocateDevicePath=NULL;break;
            case 8:fake_dev_addr[3]=pci_dev(1,2,0);break;
            case 9:screen_count=2;hm.FrameBufferBase=MOVE_OLD_BAR1;test_bs.LocateDevicePath=NULL;break;
            case 10:hm.FrameBufferBase=MOVE_OLD_BAR1+T.len1-4096;test_bs.LocateDevicePath=NULL;break;
            case 11:hm.FrameBufferBase=MOVE_OLD_BAR1;break;
        }
        capture_gop();CHECK(!topo_discover() && !pci_writes && !memory_writes && !bad_order);
    }
    return 0;
}
EXPORT int test_secondary_rediscovery(void) {
    secondary_machine();capture_gop();CHECK(topo_discover() && T.headless && move_prepare() && boot_prepare());
    screen_count=2;CHECK(!boot_install() && !memory_writes && !pci_writes);
    topo_defaults();capture_gop();CHECK(topo_discover() && !T.headless && T.fb_base==MOVE_OLD_BAR1 && move_prepare());
    CHECK(boot_prepare_gop() && boot_gop==&nv_screen);
    screen_count=1;topo_defaults();capture_gop();CHECK(topo_discover() && T.headless && move_prepare());
    CHECK(boot_prepare() && !boot_gop && !boot_fb);++hm.FrameBufferBase;
    CHECK(!boot_install() && !memory_writes && !pci_writes);return 0;
}
EXPORT int test_secondary_mirror_bounds(void) {
    secondary_machine();CHECK(secondary_prepare());
    UINT32 v;
    CHECK(move_sample(MOVE_OLD_BAR1,move_check)==EFI_INVALID_PARAMETER);
    CHECK(move_sample(MOVE_NEW_BAR1,move_check)==EFI_INVALID_PARAMETER);
    CHECK(move_mirror_read(0x1000,&v)==EFI_INVALID_PARAMETER && move_mirror_read(0x15,&v)==EFI_INVALID_PARAMETER);
    CHECK(move_mirror_read(0x24,&v)==EFI_INVALID_PARAMETER);
    T.len0=0x88000;CHECK(move_mirror_read(0x14,&v)==EFI_INVALID_PARAMETER);
    CHECK(move_transaction(&move_live,MOVE_NEW_BAR1)==MOVE_DECLINED);
    CHECK(!pci_writes && !sample_calls && !mirror_reads && !bad_order);
    secondary_machine();CHECK(secondary_prepare());T.reserve-=0x100000;
    CHECK(move_transaction(&move_live,MOVE_NEW_BAR1)==MOVE_DECLINED && !pci_writes);
    return 0;
}
EXPORT int test_secondary_mirror_failures(void) {
    for(UINTN i=1;i<=12;++i)for(UINTN error=0;error<=1;++error) {
        secondary_machine();CHECK(secondary_prepare());EFI_PCI_IO_PROTOCOL original=fake_pci[1];
        CHECK(boot_install());move_commit=boot_commit;reserved_action=secondary_action;
        mirror_fault_at=i;mirror_read_error=(BOOLEAN)error;
        CHECK(allocation_trial(test_self)==ALLOCATION_PASS && !move_retained && !boot_large && !reserved);
        EFI_STATUS fault=error?EFI_DEVICE_ERROR:EFI_COMPROMISED_DATA;
        if(i<=6)CHECK(!move_started && !pci_writes && move_decline && mirror_before.status==fault);
        else CHECK(move_started && move_registers_restored && resize_original_mask_verified &&
                   mirror_after.status==fault && mirror_restored.status==EFI_SUCCESS);
        boot_uninstall();CHECK(!boot_installed && same(&original,&fake_pci[1],sizeof(original)));
        CHECK(!memory_writes && !bad_order && fake_original() && !sample_calls);
    }
    return 0;
}
EXPORT int test_secondary_unverified_restore_stops(void) {
    for(UINTN i=13;i<=18;++i) {
        secondary_machine();CHECK(secondary_prepare());reserved_action=secondary_action;
        mirror_fault_at=i; /* No commit callback. The transaction must roll back. */
        CHECK(allocation_trial(test_self)==ALLOCATION_UNSAFE && reserved && !free_calls);
        CHECK(move_registers_restored && EFI_ERROR(mirror_restored.status) && !bad_order && !sample_calls);
    }
    return 0;
}
EXPORT int test_secondary_write_rollback(void) {
    for(UINTN i=1;i<=15;++i) {
        secondary_machine();CHECK(secondary_prepare() && boot_install());
        move_commit=boot_commit;reserved_action=secondary_action;fail_write=i;partial_write=TRUE;
        CHECK(allocation_trial(test_self)==ALLOCATION_PASS && !move_retained && !reserved);
        CHECK(fake_original() && move_registers_restored && mirror_restored.status==EFI_SUCCESS);
        CHECK(!sample_calls && !memory_writes && !bad_order);boot_uninstall();
    }
    return 0;
}
static const CHAR16 *menu_keys;
static EFI_STATUS EFIAPI menu_reset(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *input,BOOLEAN extended) {
    (void)input;(void)extended;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI menu_key(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *input,EFI_INPUT_KEY *key) {
    (void)input;if(!*menu_keys)return EFI_DEVICE_ERROR;
    key->ScanCode=0;key->UnicodeChar=*menu_keys++;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI menu_delay(UINTN us){(void)us;return EFI_SUCCESS;}
EXPORT int test_secondary_menu(void) {
    secondary_machine();CHECK(secondary_prepare());
    static EFI_SYSTEM_TABLE table;static EFI_SIMPLE_TEXT_INPUT_PROTOCOL input;
    table.ConIn=&input;st=&table;input.Reset=menu_reset;input.ReadKeyStroke=menu_key;
    test_bs.Stall=menu_delay;auto_resize=FALSE;
    menu_keys=L"b\r";CHECK(choose_trial(boot_prepared,TRUE) && *menu_keys=='\r');
    menu_keys=L"B";CHECK(choose_trial(TRUE,TRUE) && !*menu_keys);
    menu_keys=L"\r";CHECK(!choose_trial(TRUE,TRUE));
    menu_keys=L"bp";CHECK(!choose_trial(FALSE,TRUE) && !*menu_keys);
    CHECK(!pci_writes && !memory_writes);return 0;
}
