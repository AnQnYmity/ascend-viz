module {
  func.func private @ascend.copy_gm_to_ub(memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index)
  func.func private @ascend.copy_gm_to_ub_pad(memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index)
  func.func private @ascend.copy_ub_to_gm(memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index)
  func.func private @ascend.copy_ub_to_gm_pad(memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index)
  func.func private @ascend.add(memref<12288xf32, 2>, index, index, index, index)
  func.func private @ascend.sync()

  func.func @vector_add(%a: memref<?xf32, 1>, %b: memref<?xf32, 1>, %c: memref<?xf32, 1>, %ub: memref<12288xf32, 2>, %n: index)
      attributes {ascendc.kernel = "vector_add", ascendc.tile_elems = 4096 : i64, ascendc.blocks = 8 : i64} {
    %c0 = arith.constant 0 : index
    %c1 = arith.constant 1 : index
    %c4096 = arith.constant 4096 : index
    %tileCount = arith.ceildivui %n, %c4096 : index
    scf.for %t = %c0 to %tileCount step %c1 {
      %begin = arith.muli %t, %c4096 : index
      %remaining = arith.subi %n, %begin : index
      %valid = arith.minui %remaining, %c4096 : index
      %isTail = arith.cmpi ult, %valid, %c4096 : index
      scf.if %isTail {
        func.call @ascend.copy_gm_to_ub_pad(%a, %ub, %begin, %c0, %valid) : (memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index) -> ()
        func.call @ascend.copy_gm_to_ub_pad(%b, %ub, %begin, %c4096, %valid) : (memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index) -> ()
      } else {
        func.call @ascend.copy_gm_to_ub(%a, %ub, %begin, %c0, %valid) : (memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index) -> ()
        func.call @ascend.copy_gm_to_ub(%b, %ub, %begin, %c4096, %valid) : (memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index) -> ()
      }
      %c8192 = arith.constant 8192 : index
      func.call @ascend.add(%ub, %c0, %c4096, %c8192, %valid) : (memref<12288xf32, 2>, index, index, index, index) -> ()
      func.call @ascend.copy_ub_to_gm(%c, %ub, %c8192, %begin, %valid) : (memref<?xf32, 1>, memref<12288xf32, 2>, index, index, index) -> ()
    }
    func.call @ascend.sync() : () -> ()
    return
  }
}
