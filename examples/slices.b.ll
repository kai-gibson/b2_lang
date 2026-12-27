; ModuleID = 'my_module'
source_filename = "my_module"

@abort.fmt = private unnamed_addr constant [81 x i8] c"Abort: Attemped to access array outside bounds. Index: %lli, array length: %lli\0A\00", align 1

declare i32 @printf(ptr, ...)

declare void @abort()

declare i32 @dprintf(i32, ptr, ...)

define i32 @sum({ ptr, i64 } %slice) {
entry:
  %sum = alloca i32, align 4
  %index = alloca i64, align 8
  %slice.addr = alloca { ptr, i64 }, align 8
  store { ptr, i64 } %slice, ptr %slice.addr, align 8
  store i64 0, ptr %index, align 4
  store i32 0, ptr %sum, align 4
  br label %loop.body

loop.body:                                        ; preds = %bounds.inside, %entry
  %index1 = load i64, ptr %index, align 4
  %0 = getelementptr inbounds nuw { ptr, i64 }, ptr %slice.addr, i32 0, i32 1
  %1 = load i64, ptr %0, align 4
  %gtetmp = icmp uge i64 %index1, %1
  br i1 %gtetmp, label %if.then, label %if.end

loop.end:                                         ; preds = %if.then
  %sum6 = load i32, ptr %sum, align 4
  ret i32 %sum6

if.then:                                          ; preds = %loop.body
  br label %loop.end

if.end:                                           ; preds = %loop.body
  %sum2 = load i32, ptr %sum, align 4
  %index3 = load i64, ptr %index, align 4
  %2 = getelementptr inbounds nuw { ptr, i64 }, ptr %slice.addr, i32 0, i32 0
  %slice.ptr = load ptr, ptr %2, align 8
  %3 = getelementptr inbounds nuw { ptr, i64 }, ptr %slice.addr, i32 0, i32 1
  %slice.len = load i64, ptr %3, align 4
  %ult.tmp = icmp ult i64 %index3, %slice.len
  br i1 %ult.tmp, label %bounds.inside, label %bounds.outside

bounds.inside:                                    ; preds = %if.end
  %4 = getelementptr i32, ptr %slice.ptr, i64 %index3
  %5 = load i32, ptr %4, align 4
  %addtmp = add i32 %sum2, %5
  store i32 %addtmp, ptr %sum, align 4
  %index4 = load i64, ptr %index, align 4
  %addtmp5 = add i64 %index4, 1
  store i64 %addtmp5, ptr %index, align 4
  br label %loop.body

bounds.outside:                                   ; preds = %if.end
  %6 = call i32 (i32, ptr, ...) @dprintf(i32 2, ptr @abort.fmt, i64 %index3, i64 %slice.len)
  call void @abort()
  unreachable
}

define i32 @main() {
entry:
  %agg.tmp = alloca { ptr, i64 }, align 8
  %array = alloca [8 x i32], align 4
  %0 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 0
  store i32 1, ptr %0, align 4
  %1 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 1
  store i32 2, ptr %1, align 4
  %2 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 2
  store i32 3, ptr %2, align 4
  %3 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 3
  store i32 4, ptr %3, align 4
  %4 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 4
  store i32 5, ptr %4, align 4
  %5 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 5
  store i32 6, ptr %5, align 4
  %6 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 6
  store i32 7, ptr %6, align 4
  %7 = getelementptr inbounds [8 x i32], ptr %array, i64 0, i64 7
  store i32 8, ptr %7, align 4
  %8 = getelementptr inbounds nuw { ptr, i64 }, ptr %agg.tmp, i32 0, i32 0
  %9 = getelementptr inbounds nuw { ptr, i64 }, ptr %agg.tmp, i32 0, i32 1
  store ptr %array, ptr %8, align 8
  store i64 8, ptr %9, align 4
  %10 = load { ptr, i64 }, ptr %agg.tmp, align 8
  %11 = call i32 @sum({ ptr, i64 } %10)
  ret i32 %11
}
