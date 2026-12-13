module {
  func.func private @ascend.copy_gm_to_ub(memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index)
  func.func private @ascend.add_tiles(memref<4096xf32, 2>, memref<4096xf32, 2>, memref<4096xf32, 2>, index)
  func.func private @ascend.copy_ub_to_gm(memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index)

  func.func @vector_add_pipeline(%a: memref<?xf32, 1>, %b: memref<?xf32, 1>, %c: memref<?xf32, 1>,
                                 %uA: memref<4096xf32, 2>, %uB: memref<4096xf32, 2>, %uC: memref<4096xf32, 2>,
                                 %n: index)
      attributes {ascendc.kernel = "vector_add_pipeline", ascendc.tile_elems = 4096 : i64, ascendc.mode = "pipeline", ascendc.blocks = 8 : i64} {
    %c0 = arith.constant 0 : index
    %c1 = arith.constant 1 : index
    %c4096 = arith.constant 4096 : index
    %tileCount = arith.ceildivui %n, %c4096 : index

    // 预取第 0 块；后面的循环每次预取下一块。
    %valid0 = arith.minui %n, %c4096 : index
    func.call @ascend.copy_gm_to_ub(%a, %uA, %c0, %c0, %valid0) : (memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index) -> ()
    func.call @ascend.copy_gm_to_ub(%b, %uB, %c0, %c0, %valid0) : (memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index) -> ()

    scf.for %t = %c0 to %tileCount step %c1 {
      %next = arith.addi %t, %c1 : index
      %hasNext = arith.cmpi ult, %next, %tileCount : index
      scf.if %hasNext {
        %beginNext = arith.muli %next, %c4096 : index
        %remainingNext = arith.subi %n, %beginNext : index
        %validNext = arith.minui %remainingNext, %c4096 : index
        func.call @ascend.copy_gm_to_ub(%a, %uA, %beginNext, %c0, %validNext) : (memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index) -> ()
        func.call @ascend.copy_gm_to_ub(%b, %uB, %beginNext, %c0, %validNext) : (memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index) -> ()
      }
      %begin = arith.muli %t, %c4096 : index
      %remaining = arith.subi %n, %begin : index
      %valid = arith.minui %remaining, %c4096 : index
      func.call @ascend.add_tiles(%uA, %uB, %uC, %valid) : (memref<4096xf32, 2>, memref<4096xf32, 2>, memref<4096xf32, 2>, index) -> ()
      func.call @ascend.copy_ub_to_gm(%c, %uC, %c0, %begin, %valid) : (memref<?xf32, 1>, memref<4096xf32, 2>, index, index, index) -> ()
    }
    return
  }
}
