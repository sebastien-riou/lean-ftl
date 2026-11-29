#include "ftl_internal.h"

const char* lftl_version(){
  return version;
}

uint64_t lftl_version_timestamp(){
  return version_timestamp;
}

const char* lftl_build_type(){
  return build_type;
}

void lftl_init_lib(){
  first_area = LFTL_INVALID_POINTER;
  first_area_small = LFTL_INVALID_POINTER;
  first_area_large = LFTL_INVALID_POINTER;
  first_nvm = LFTL_INVALID_POINTER;
}

void lftl_register_nvm(lftl_nvm_props_t*ctx){
  if(LFTL_INVALID_POINTER!=addr_to_nvm(ctx->base)) return;//already registered
  if(LFTL_INVALID_POINTER==first_nvm){
    first_nvm = ctx;
    ctx->next = ctx;
  } else {
    lftl_nvm_props_t*old_second = first_nvm->next;
    first_nvm->next = ctx;
    ctx->next = old_second;
  }
}

void lftl_register_area(lftl_ctx_t*ctx){
  ctx->area_type = LFTL_AREA_TYPE_STD;
  check_config(ctx);
  lftl_register_area_core(ctx, &first_area);
}

void lftl_register_area_small(lftl_ctx_t*ctx){
  ctx->area_type = LFTL_AREA_TYPE_SMALL;
  check_config(ctx);
  lftl_register_area_core(ctx, &first_area_small);
}

void lftl_register_area_large(lftl_ctx_t*ctx){
  ctx->area_type = LFTL_AREA_TYPE_LARGE;
  check_config(ctx);
  lftl_register_area_core(ctx, &first_area_large);
}

void lftl_format(lftl_ctx_t*ctx){
  DEBUG_PRINTLN("lftl_format entry");
  if(ctx->nvm_props->write_size>LFTL_WU_MAX_SIZE) raise_error(ctx,LFTL_ERROR_WU_SIZE_TOO_LARGE);
  if(lftl_is_small(ctx)){
    format_small(ctx);
  } else if(lftl_is_large(ctx)){
    format_large(ctx);
  } else {
    nvm_erase(ctx,ctx->nvm_props,ctx->area,n_pages(ctx));
    ctx->data = ctx->area;
    write_meta(ctx, 0, 1);
  }
  DEBUG_PRINTLN("lftl_format exit");
}

lftl_ctx_t*lftl_get_ctx_std(const void*const addr){
  return addr_to_area_std(addr);
}

lftl_ctx_t*lftl_get_ctx_small(const void*const addr){
  return addr_to_area_small(addr);
}

lftl_ctx_t*lftl_get_ctx_large(const void*const addr){
  return addr_to_area_large(addr);
}

lftl_ctx_t*lftl_get_ctx(const void*const addr){
  lftl_ctx_t*ctx = lftl_get_ctx_std(addr);
  if(LFTL_INVALID_POINTER != ctx) return ctx;
  ctx = lftl_get_ctx_small(addr);
  if(LFTL_INVALID_POINTER != ctx) return ctx;
  return lftl_get_ctx_large(addr);
}

bool lftl_is_small(const lftl_ctx_t*const ctx){
  return ctx->area_type == LFTL_AREA_TYPE_SMALL;
}

bool lftl_is_large(const lftl_ctx_t*const ctx){
  return ctx->area_type == LFTL_AREA_TYPE_LARGE;
}

void lftl_scan_status(lftl_ctx_t*ctx, lftl_scan_status_t*status){
  if(!lftl_is_small(ctx) && !lftl_is_large(ctx)){
    //no log: nothing is ever pending, the area is never stuck
    if(LFTL_INVALID_POINTER == ctx->data) find_current_slot(ctx);
    status->version = get_slot_version(ctx,get_current_slot_index(ctx));
    status->remaining_cuts = 0xFFFF;
    status->pending = LFTL_REPAIR_NONE;
    status->stuck = 0;
    return;
  }
  if(LFTL_INVALID_POINTER == ctx->data) log_scan(ctx);
  status->version = ctx->log.version;
  status->remaining_cuts = log_remaining_cuts(ctx);
  status->pending = (LOG_PENDING_POINTER == ctx->data) ? ctx->log.pending : LFTL_REPAIR_NONE;
  status->stuck = 0 != ctx->log.stuck;
}

void lftl_complete_scan(lftl_ctx_t*ctx){
  if(!lftl_is_small(ctx) && !lftl_is_large(ctx)){
    if(LFTL_INVALID_POINTER == ctx->data) find_current_slot(ctx);
    return;
  }
  log_complete(ctx);
}

void lftl_read_unproven(lftl_ctx_t*ctx, void*dst, const void*const src_nvm_addr, uintptr_t size){
  if(lftl_is_large(ctx)){
    if(0==size) return;
    check_in_data(ctx, src_nvm_addr, size);
    large_scanned(ctx);
    large_require_sound(ctx);
    large_read_data(ctx,dst,(uintptr_t)src_nvm_addr - (uintptr_t)ctx->area,size);
    return;
  }
  if(!lftl_is_small(ctx)){
    lftl_read(ctx,dst,src_nvm_addr,size);
    return;
  }
  if(0==size) return;
  check_in_data(ctx, src_nvm_addr, size);
  if(LFTL_INVALID_POINTER == ctx->data) log_scan(ctx);
  const uint8_t*base = (const uint8_t*)ctx->data;
  //a repair is pending: the record the scan chose, the one the repair makes current
  if(LOG_PENDING_POINTER == ctx->data) base = small_record_data(ctx,small_record_addr(ctx,ctx->log.d_unit,ctx->log.d_pos));
  const uintptr_t offset = (uintptr_t)src_nvm_addr - (uintptr_t)ctx->area;
  nvm_read(ctx,ctx->nvm_props,dst,base + offset,size);
}

bool lftl_check_data(lftl_ctx_t*ctx){
  if(!lftl_is_large(ctx)) raise_error(ctx,LFTL_ERROR_BAD_CONFIG);
  large_scanned(ctx);
  return large_check(ctx);
}

void lftl_read_unchecked(lftl_ctx_t*ctx, void*dst, const void*const src_nvm_addr, uintptr_t size){
  if(!lftl_is_large(ctx)) raise_error(ctx,LFTL_ERROR_BAD_CONFIG);
  if(0==size) return;
  check_in_data(ctx, src_nvm_addr, size);
  large_scanned(ctx);
  large_read_data(ctx,dst,(uintptr_t)src_nvm_addr - (uintptr_t)ctx->area,size);
}

void lftl_repair_checksum(lftl_ctx_t*ctx){
  if(!lftl_is_large(ctx)) raise_error(ctx,LFTL_ERROR_BAD_CONFIG);
  large_repair_checksum(ctx);
}

void lftl_erase_all(lftl_ctx_t*ctx){
  if(lftl_is_small(ctx)){
    erase_small(ctx);
  } else if(lftl_is_large(ctx)){
    large_update(ctx,ctx->area,LFTL_INVALID_POINTER,0,false);
  } else {
    erase(ctx, ctx->area, ctx->data_size);//dst_nvm_addr is area because erase function does the address translation
  }
}

void lftl_basic_write(lftl_ctx_t*dst_ctx, void*const dst_nvm_addr, const void*const src, uintptr_t size){
  if(0==size) return;
  if(lftl_is_small(dst_ctx)){
    write_small(dst_ctx,dst_nvm_addr,src,size);
  } else if(lftl_is_large(dst_ctx)){
    large_update(dst_ctx,dst_nvm_addr,src,size,true);
  } else {
    write_core(dst_ctx,dst_nvm_addr,src,size,NO_TRANSACTION,UNALIGNED);
  }
}

void lftl_read(lftl_ctx_t*ctx, void*dst, const void*const src_nvm_addr, uintptr_t size){
  DEBUG_PRINTLN("lftl_read entry");
  if(0==size) return;
  if(lftl_is_large(ctx)){
    check_in_data(ctx, src_nvm_addr, size);
    log_require_ready(ctx);
    large_require_sound(ctx);
    large_read_data(ctx,dst,(uintptr_t)src_nvm_addr - (uintptr_t)ctx->area,size);
    return;
  }
  const void*const phy_addr = translate_addr(ctx, src_nvm_addr, size);
  nvm_read(ctx,ctx->nvm_props,dst, phy_addr, size);
  DEBUG_PRINTLN("lftl_read exit");
}

void lftl_transaction_start(lftl_ctx_t*dst_ctx, void *const transaction_tracker){
  if(lftl_is_small(dst_ctx)) raise_error(dst_ctx,LFTL_ERROR_SMALL_TRANSACTION_UNSUPPORTED);
  if(lftl_is_large(dst_ctx)){
    large_txn_start(dst_ctx,transaction_tracker);
    return;
  }
  if(LFTL_INVALID_POINTER != dst_ctx->transaction_tracker) raise_error(dst_ctx,LFTL_ERROR_TRANSACTION_ONGOING);
  //next_slot needs the current slot, which nothing may have located yet after a reset
  if(LFTL_INVALID_POINTER == dst_ctx->data) find_current_slot(dst_ctx);
  const unsigned int index = next_slot(dst_ctx);
  //erase next slot
  erase_slot(dst_ctx,index);
  //start tracking only once nothing can fail anymore, so that an error leaves no transaction behind
  dst_ctx->transaction_tracker = transaction_tracker;
  const uint32_t size = LFTL_TRANSACTION_TRACKER_SIZE(dst_ctx);
  memset(dst_ctx->transaction_tracker,0,size);
}

void lftl_transaction_write(lftl_ctx_t*dst_ctx, void*const dst_nvm_addr, const void*const src, uintptr_t size){
  if(LFTL_INVALID_POINTER == dst_ctx->transaction_tracker) raise_error(dst_ctx,LFTL_ERROR_NO_TRANSACTION);
  //the tracker is indexed from dst_nvm_addr: check the range first
  check_in_data(dst_ctx, dst_nvm_addr, size);
  //check/update transaction tracker
  const uint32_t write_size = dst_ctx->nvm_props->write_size;
  const uint32_t n_write_units = size / write_size;
  const uintptr_t offset = (uintptr_t)dst_nvm_addr - (uintptr_t)dst_ctx->area;
  const uint32_t offset_wu = offset / write_size;
  uint8_t*tracker = (uint8_t*)dst_ctx->transaction_tracker;
  for(uintptr_t i = 0; i < n_write_units; i++){
    const uint32_t wu_index = offset_wu+i;
    const uint32_t byte_index = wu_index / BITS_PER_BYTE;
    const uint32_t bit_index = wu_index % BITS_PER_BYTE;
    const uint8_t mask = 1 << bit_index;
    if(tracker[byte_index] & mask) raise_error(dst_ctx,LFTL_ERROR_TRANSACTION_OVERWRITE);
    tracker[byte_index] |= mask;
  }
  if(lftl_is_large(dst_ctx)){
    large_txn_write(dst_ctx,dst_nvm_addr,src,size,ALIGNED);
    return;
  }
  write_core(dst_ctx,dst_nvm_addr,src,size,TRANSACTION, ALIGNED);
}

void lftl_transaction_write_any(lftl_ctx_t*dst_ctx, void*const dst_nvm_addr, const void*const src, uintptr_t size){
  const uint32_t write_size = dst_ctx->nvm_props->write_size;
  const uintptr_t addr_misalignement = ((uintptr_t)dst_nvm_addr % write_size);
  const bool addr_is_aligned = 0 == addr_misalignement;
  const bool size_is_aligned = 0 == (size % write_size);
  if(addr_is_aligned & size_is_aligned) {
    lftl_transaction_write(dst_ctx, dst_nvm_addr, src, size);
  } else {
    if(LFTL_INVALID_POINTER == dst_ctx->transaction_tracker) raise_error(dst_ctx,LFTL_ERROR_NO_TRANSACTION);
    //the tracker is indexed from dst_nvm_addr: check the range first
    check_in_data(dst_ctx, dst_nvm_addr, size);
    //check/update transaction tracker
    const uintptr_t dst_nvm_addr_aligned = (uintptr_t)dst_nvm_addr - addr_misalignement;
    const uint32_t n_write_units = LFTL_DIV_CEIL(size+addr_misalignement,write_size);
    const uintptr_t offset = dst_nvm_addr_aligned - (uintptr_t)dst_ctx->area;
    const uint32_t offset_wu = offset / write_size;
    uint8_t*tracker = (uint8_t*)dst_ctx->transaction_tracker;
    for(uintptr_t i = 0; i < n_write_units; i++){
      const uint32_t wu_index = offset_wu+i;
      const uint32_t byte_index = wu_index / BITS_PER_BYTE;
      const uint32_t bit_index = wu_index % BITS_PER_BYTE;
      const uint8_t mask = 1 << bit_index;
      if(tracker[byte_index] & mask) raise_error(dst_ctx,LFTL_ERROR_TRANSACTION_OVERWRITE);
      tracker[byte_index] |= mask;
    }
    if(lftl_is_large(dst_ctx)){
      large_txn_write(dst_ctx,dst_nvm_addr,src,size,UNALIGNED);
      return;
    }
    write_core(dst_ctx,dst_nvm_addr,src,size,TRANSACTION, UNALIGNED);
  }
  
}

void lftl_transaction_commit(lftl_ctx_t*dst_ctx){
  if(LFTL_INVALID_POINTER == dst_ctx->transaction_tracker) raise_error(dst_ctx,LFTL_ERROR_NO_TRANSACTION);
  if(lftl_is_large(dst_ctx)){
    large_txn_commit(dst_ctx);
    return;
  }
  //lookup transaction tracker and copy unwritten write units
  const uint32_t write_size = dst_ctx->nvm_props->write_size;
  const uint32_t n_write_units = dst_ctx->data_size / write_size;
  uintptr_t nvm_addr = (uintptr_t)dst_ctx->area;
  uint8_t*tracker = (uint8_t*)dst_ctx->transaction_tracker;
  uint32_t wu_cnt=0;
  for(uintptr_t i = 0; i < LFTL_DIV_CEIL(n_write_units,BITS_PER_BYTE); i++){
    const uint8_t track_byte = tracker[i];
    uint8_t mask = 1;
    //Note: this inner loop's own natural exit (bi==BITS_PER_BYTE) only
    //happens on a byte that isn't the transaction's last tracked byte, i.e.
    //an area with data_size > BITS_PER_BYTE*write_size; every area in the
    //current test harness has data_size <= BITS_PER_BYTE*write_size, so the
    //`break` below always fires first and this exit is never reached.
    for(unsigned int bi = 0; bi < BITS_PER_BYTE; bi++){
      if(0 == (track_byte & mask)){
        uint64_t buf[SIZE64(write_size)];
        lftl_read(dst_ctx,buf,(void*)nvm_addr,write_size);
        write_core(dst_ctx,(void*)nvm_addr,buf,write_size,TRANSACTION,ALIGNED);//TODO: optimize, at least by doing address translation once and calling nvm_write directly.
      }
      mask = mask << 1;
      nvm_addr += write_size;
      wu_cnt++;
      if(wu_cnt == n_write_units) break;
    }
  }
  //increment version and write new meta data in next slot
  const unsigned int index = next_slot(dst_ctx);
  uint8_t*const base = slot_base(dst_ctx, index);
  const uint32_t version = 1 + get_slot_version(dst_ctx, get_current_slot_index(dst_ctx));
  write_meta(dst_ctx, index, version);
  //update context
  dst_ctx->data = base;
  dst_ctx->transaction_tracker = LFTL_INVALID_POINTER;
}

void lftl_transaction_abort(lftl_ctx_t*dst_ctx){
  dst_ctx->transaction_tracker = LFTL_INVALID_POINTER;
}

void lftl_transaction_read(lftl_ctx_t*ctx, void*dst, const void*const src_nvm_addr, uintptr_t size){
  if(LFTL_INVALID_POINTER == ctx->transaction_tracker) raise_error(ctx,LFTL_ERROR_NO_TRANSACTION);
  if(0==size) return;
  check_in_data(ctx, src_nvm_addr, size);
  if(lftl_is_large(ctx)){
    log_require_ready(ctx);
    large_txn_read(ctx,dst,(uintptr_t)src_nvm_addr - (uintptr_t)ctx->area,size);
    return;
  }
  const uint32_t write_size = ctx->nvm_props->write_size;
  const uintptr_t offset = (uintptr_t)src_nvm_addr - (uintptr_t)ctx->area;
  const uintptr_t end = offset + size;
  uint8_t*tracker = (uint8_t*)ctx->transaction_tracker;
  const unsigned int index = next_slot(ctx);
  uint8_t*const base = slot_base(ctx, index);
  uint8_t*dst8 = (uint8_t*)dst;
  uintptr_t pos = offset;
  while(pos < end){
    //read up to the end of the write unit holding pos (src_nvm_addr and size may be unaligned)
    const uintptr_t wu_index = pos / write_size;
    const uintptr_t wu_end = (wu_index + 1) * write_size;
    const uintptr_t chunk = (wu_end < end ? wu_end : end) - pos;
    const uint32_t byte_index = wu_index / BITS_PER_BYTE;
    const uint32_t bit_index = wu_index % BITS_PER_BYTE;
    const uint8_t mask = 1 << bit_index;
    if(tracker[byte_index] & mask) {
      //read new data
      void*phy_addr = base + pos;
      nvm_read(ctx,ctx->nvm_props,dst8, phy_addr, chunk);
    }else{
      //read current data
      void*phy_addr = (uint8_t*)(ctx->data) + pos;
      nvm_read(ctx,ctx->nvm_props,dst8, phy_addr, chunk);
    }
    dst8 += chunk;
    pos += chunk;
  }
}

void lftl_write(lftl_ctx_t*dst_ctx, void*const dst_nvm_addr, const void*const src, uintptr_t size){
  if(0==size) return;
  if(lftl_is_small(dst_ctx)){
    write_small(dst_ctx, dst_nvm_addr, src, size);
  }else{
    if(dst_ctx->transaction_tracker == LFTL_INVALID_POINTER){
      lftl_basic_write(dst_ctx, dst_nvm_addr, src, size);
    } else {
      lftl_transaction_write(dst_ctx, dst_nvm_addr, src, size);
    }
  }
}

void lftl_write_any(lftl_ctx_t*dst_ctx, void*const dst_nvm_addr, const void*const src, uintptr_t size){
  if(0==size) return;
  if(dst_ctx->transaction_tracker == LFTL_INVALID_POINTER){
    lftl_basic_write(dst_ctx, dst_nvm_addr, src, size);
  } else {
    lftl_transaction_write_any(dst_ctx, dst_nvm_addr, src, size);
  }
}

void lftl_read_newer(lftl_ctx_t*ctx, void*dst, const void*const src_nvm_addr, uintptr_t size){
  if(0==size) return;
  DEBUG_PRINTLN("lftl_read_newer entry");
  if(ctx->transaction_tracker == LFTL_INVALID_POINTER){
    lftl_read(ctx, dst, src_nvm_addr, size);
  } else {
    lftl_transaction_read(ctx, dst, src_nvm_addr, size);
  }
  DEBUG_PRINTLN("lftl_read_newer exit");
}

void lftl_memread(void*dst, const void*const src, uintptr_t size){
  DEBUG_PRINTLN("lftl_memread entry");
  lftl_ctx_t*ctx;
  lftl_nvm_props_t*nvm_props = addr_to_area_and_nvm(src,&ctx);
  if(LFTL_INVALID_POINTER==nvm_props) { // regular memory
    memcpy(dst,src,size);
  } else { // NVM, in or out of any LFTL area
    if(LFTL_INVALID_POINTER!=ctx) lftl_read(ctx,dst,src,size);
    else nvm_read(LFTL_INVALID_POINTER,nvm_props,dst,src,size); // outside of LFTL area but within NVM
  }
  DEBUG_PRINTLN("lftl_memread exit");
}

void lftl_memread_newer(void*dst, const void*const src, uintptr_t size){
  DEBUG_PRINTLN("lftl_memread_newer entry");
  lftl_ctx_t*ctx;
  lftl_nvm_props_t*nvm_props = addr_to_area_and_nvm(src,&ctx);
  if(LFTL_INVALID_POINTER==nvm_props) { // regular memory
    memcpy(dst,src,size);
  } else { // NVM, in or out of any LFTL area
    if(LFTL_INVALID_POINTER!=ctx) lftl_read_newer(ctx,dst,src,size);
    else nvm_read(LFTL_INVALID_POINTER,nvm_props,dst,src,size); // outside of LFTL area but within NVM
  }
  DEBUG_PRINTLN("lftl_memread_newer exit");
}
