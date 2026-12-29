$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$natives = Join-Path $root "ext\natives"

$cppTypes = @{ "Any" = "Any"; "u64" = "uint64_t"; "int" = "int"; "BOOL" = "bool"; "float" = "float"; "Entity" = "Entity"; "Vector3" = "Vector3"; "const char*" = "const char *"; "Any*" = "Any *"; "Any&" = "Any *"; "int*" = "int *"; "float*" = "float *"; "BOOL*" = "bool *"; "Vector3*" = "Vector3 *"; "Entity*" = "Entity *" }
$cppResults = @{ "void" = "void"; "int" = "int"; "BOOL" = "bool"; "float" = "float"; "Entity" = "Entity"; "Vector3" = "Vector3" }
$cppTakes = @{ "void" = "none"; "int" = "integer"; "BOOL" = "boolean"; "float" = "number"; "Entity" = "entity"; "Vector3" = "vector" }
$bloodTypes = @{ "Any" = "u64"; "u64" = "u64"; "int" = "i32"; "BOOL" = "bool"; "float" = "f32"; "Entity" = "engine.Entity"; "Vector3" = "engine.Vector3"; "const char*" = "str"; "Any*" = "u64"; "Any&" = "u64"; "int*" = "i32"; "float*" = "f32"; "BOOL*" = "bool"; "Vector3*" = "engine.Vector3"; "Entity*" = "engine.Entity" }
$bloodResults = @{ "void" = $null; "int" = "i32"; "BOOL" = "bool"; "float" = "f32"; "Entity" = "engine.Entity"; "Vector3" = "engine.Vector3" }
$bloodPuts = @{ "Any" = "any"; "u64" = "any"; "int" = "int"; "BOOL" = "bool"; "float" = "float"; "Entity" = "entity"; "Vector3" = "vector" }
$bloodTakes = @{ "int" = "integer"; "BOOL" = "boolean"; "float" = "number"; "Entity" = "entity"; "Vector3" = "vector" }
$csTypes = @{ "Any" = "Any"; "u64" = "ulong"; "int" = "int"; "BOOL" = "bool"; "float" = "float"; "Entity" = "Entity"; "Vector3" = "Vector3"; "const char*" = "string"; "Any*" = "ref Any"; "Any&" = "ref Any"; "int*" = "ref int"; "float*" = "ref float"; "BOOL*" = "ref bool"; "Vector3*" = "ref Vector3"; "Entity*" = "ref Entity" }
$csResults = @{ "void" = "void"; "int" = "int"; "BOOL" = "bool"; "float" = "float"; "Entity" = "Entity"; "Vector3" = "Vector3" }
$csRuns = @{ "void" = "Run"; "int" = "RunInt"; "BOOL" = "RunBool"; "float" = "RunFloat"; "Entity" = "RunEntity"; "Vector3" = "RunVector" }
$csTakes = @{ "any" = "TookAny"; "int" = "TookInt"; "float" = "TookFloat"; "bool" = "TookBool"; "vector" = "TookVector"; "entity" = "TookEntity" }
$csKeywords = @("abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const", "continue", "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern", "false", "finally", "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock", "long", "namespace", "new", "null", "object", "operator", "out", "override", "params", "private", "protected", "public", "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string", "struct", "switch", "this", "throw", "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort", "using", "virtual", "void", "volatile", "while", "call", "result")
$outs = @{ "Any*" = "any"; "Any&" = "any"; "int*" = "int"; "float*" = "float"; "BOOL*" = "bool"; "Vector3*" = "vector"; "Entity*" = "entity" }
$cppKeywords = @("alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "const", "continue", "default", "delete", "do", "double", "else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "not", "operator", "or", "private", "protected", "public", "register", "return", "short", "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "while", "call", "args")
$bloodKeywords = @("as", "assert", "break", "catch", "const", "continue", "defer", "else", "enum", "errdefer", "extern", "fail", "fails", "false", "fn", "for", "if", "impl", "in", "is", "let", "linear", "loop", "match", "move", "mut", "namespace", "needs", "priv", "provide", "pub", "return", "self", "service", "struct", "test", "trait", "true", "try", "type", "use", "where", "while", "call", "engine")

function Unique($names, $keywords) {
        $seen = @{}
        $out = @()
        foreach ($name in $names) {
                if ($keywords -ccontains $name) {
                        $name = $name + "_"
                }
                $count = if ($seen.ContainsKey($name)) { $seen[$name] } else { 0 }
                $seen[$name] = $count + 1
                $out += if ($count -eq 0) { $name } else { "{0}_{1}" -f $name, $count }
        }
        return ,$out
}

$database = [System.IO.File]::ReadAllText((Join-Path $natives "natives.json")) | ConvertFrom-Json
$rows = New-Object System.Collections.Generic.List[object]
foreach ($space in $database.PSObject.Properties) {
        foreach ($native in $space.Value.PSObject.Properties) {
                $entry = $native.Value
                if ($null -eq $entry.return_type -or $null -eq $entry.params) {
                        continue
                }
                $params = @($entry.params | ForEach-Object { ,@($_.type, $_.name, $(if ($null -ne $_.bytes) { [int]$_.bytes } else { 0 }), $(if ($null -ne $_.direction) { [string]$_.direction } else { "" }), ($_.objects -eq $true)) })
                $rows.Add([pscustomobject]@{ Space = $space.Name; Name = $entry.name; Hash = [Convert]::ToUInt64($native.Name.Substring(2), 16); Result = $entry.return_type; Params = $params; Index = $rows.Count })
        }
}
$rows.Sort([System.Comparison[object]] {
        param($a, $b)
        $order = [string]::CompareOrdinal($a.Space, $b.Space)
        if ($order -eq 0) {
                $order = [string]::CompareOrdinal($a.Name, $b.Name)
        }
        if ($order -eq 0) {
                $order = $a.Index.CompareTo($b.Index)
        }
        return $order
})

function Cells($param) {
        if ($param[0] -eq "Any*" -and $param[2] -gt 8) {
                return [int][Math]::Ceiling($param[2] / 8)
        }
        return 0
}

function VectorRef($param) {
        return $param[0] -eq "Vector3*" -and @("in", "inout") -contains $param[3]
}

foreach ($row in $rows) {
        $slots = 0
        foreach ($param in $row.Params) {
                $slots += if ($param[0] -eq "Entity" -or $param[0] -eq "Vector3") { 2 } else { 1 }
                if ($param[2] -gt 256 -or ($param[2] -gt 0 -and -not $param[0].EndsWith("*")) -or ($param[2] -gt 0 -and @("in", "out", "inout") -notcontains $param[3])) {
                        Write-Host ("{0} gives {1} a size of {2} bytes with direction {3}, but only pointers up to 256 bytes with direction in, out or inout are taken" -f $row.Name, $param[1], $param[2], $param[3])
                        exit 1
                }
                if ($param[4] -and -not $param[0].EndsWith("*")) {
                        Write-Host ("{0} marks {1} as holding game object addresses, but only pointers can" -f $row.Name, $param[1])
                        exit 1
                }
        }
        $refs =@($row.Params | Where-Object { (Cells $_) -gt 0 -or (VectorRef $_) }).Count
        if ($slots -gt 32 -or $refs -gt 8) {
                Write-Host ("{0} takes {1} argument slots and {2} sized pointers, more than the 32 and 8 a native call carries" -f $row.Name, $slots, $refs)
                exit 1
        }
}

$cpp = New-Object System.Collections.Generic.List[string]
$cpp.AddRange([string[]]@("#pragma once", "", "#include `"../../scripthook.h`"", ""))
$space = $null
foreach ($row in $rows) {
        if ($row.Space -cne $space) {
                if ($null -ne $space) {
                        $cpp.RemoveAt($cpp.Count - 1)
                        $cpp.AddRange([string[]]@("}", ""))
                }
                $space = $row.Space
                $cpp.Add("namespace $space {")
        }
        $names = Unique @($row.Params | ForEach-Object { $_[1] }) $cppKeywords
        $signature = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $type = $cppTypes[$row.Params[$i][0]]
                $cells = Cells $row.Params[$i]
                if ($cells -gt 0) {
                        $signature += "Any (&{0})[{1}]" -f $names[$i], $cells
                } else {
                        $signature += $type + $(if ($type.EndsWith("*")) { "" } else { " " }) + $names[$i]
                }
        }
        $cpp.Add(("        inline {0} {1}({2})" -f $cppResults[$row.Result], $row.Name, ($signature -join ", ")))
        $cpp.Add("        {")
        $cpp.Add("                engine::detail::Call call;")
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $cells = Cells $row.Params[$i]
                if ($cells -gt 0) {
                        $cpp.Add(("                call.ref({0}, {1});" -f $names[$i], $cells))
                } elseif (VectorRef $row.Params[$i]) {
                        $cpp.Add(("                call.ref({0});" -f $names[$i]))
                } else {
                        $cpp.Add(("                call.{0}({1});" -f $(if ($outs.ContainsKey($row.Params[$i][0])) { "out" } else { "put" }), $names[$i]))
                }
        }
        $cpp.Add(("                {0}call.{1}(0x{2:X16}ull);" -f $(if ($row.Result -eq "void") { "" } else { "return " }), $cppTakes[$row.Result], $row.Hash))
        $cpp.Add("        }")
        $cpp.Add("")
}
if ($null -ne $space) {
        if ($cpp[$cpp.Count - 1] -eq "") {
                $cpp.RemoveAt($cpp.Count - 1)
        }
        $cpp.AddRange([string[]]@("}", ""))
}

$blood = New-Object System.Collections.Generic.List[string]
$space = $null
foreach ($row in $rows) {
        if ($row.Space -cne $space) {
                $space = $row.Space
                $blood.Add("namespace " + $space.ToLowerInvariant().TrimStart("_"))
                $blood.Add("")
        }
        $lowered = $row.Name.ToLowerInvariant()
        if ($lowered.StartsWith("_0x")) {
                $lowered = "native_" + $lowered.Substring(3)
        }
        $names = Unique @($row.Params | ForEach-Object { $_[1].ToLowerInvariant() }) $bloodKeywords
        $signature = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $kind = $row.Params[$i][0]
                if ((Cells $row.Params[$i]) -gt 0) {
                        $signature += "mut {0}: [u64]" -f $names[$i]
                } else {
                        $signature += "{0}{1}: {2}" -f $(if ($outs.ContainsKey($kind)) { "mut " } else { "" }), $names[$i], $bloodTypes[$kind]
                }
        }
        $returns = $bloodResults[$row.Result]
        $blood.Add(("pub fn {0}({1}){2} needs {{ engine.Host }} {{" -f $lowered, ($signature -join ", "), $(if ($returns) { " -> " + $returns } else { "" })))
        $blood.Add("        let call = engine.Call.new()")
        $taken = @()
        $sized = @()
        $vectors = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $kind = $row.Params[$i][0]
                $cells = Cells $row.Params[$i]
                if ($cells -gt 0) {
                        $blood.Add(("        let {0}_bytes = engine.cells_bytes({0}, {1})" -f $names[$i], $cells))
                        $blood.Add(("        call.put_ref(mut {0}_bytes)" -f $names[$i]))
                        $sized += $names[$i]
                } elseif (VectorRef $row.Params[$i]) {
                        $blood.Add(("        let {0}_bytes = engine.vector_bytes({0})" -f $names[$i]))
                        $blood.Add(("        call.put_ref(mut {0}_bytes)" -f $names[$i]))
                        $vectors += $names[$i]
                } elseif ($outs.ContainsKey($kind)) {
                        $blood.Add(("        call.out_{0}({1})" -f $outs[$kind], $names[$i]))
                        $taken += ,@($outs[$kind], $names[$i])
                } elseif ($kind -eq "const char*") {
                        $blood.Add(("        call.put_text({0})" -f $names[$i]))
                } else {
                        $blood.Add(("        call.put_{0}({1})" -f $bloodPuts[$kind], $names[$i]))
                }
        }
        $blood.Add(("        call.run(0x{0:X16})" -f $row.Hash))
        foreach ($name in $sized) {
                $blood.Add(("        engine.bytes_cells({0}_bytes, mut {0})" -f $name))
        }
        foreach ($name in $vectors) {
                $blood.Add(("        {0} = engine.bytes_vector({0}_bytes)" -f $name))
        }
        for ($slot = 0; $slot -lt $taken.Count; $slot++) {
                $blood.Add(("        {0} = call.took_{1}({2})" -f $taken[$slot][1], $taken[$slot][0], $slot))
        }
        if ($returns) {
                $blood.Add(("        call.{0}()" -f $bloodTakes[$row.Result]))
        }
        $blood.AddRange([string[]]@("}", ""))
}

$cs = New-Object System.Collections.Generic.List[string]
$space = $null
foreach ($row in $rows) {
        if ($row.Space -cne $space) {
                if ($null -ne $space) {
                        $cs.RemoveAt($cs.Count - 1)
                        $cs.AddRange([string[]]@("}", ""))
                }
                $space = $row.Space
                $cs.Add("public static unsafe class $space {")
        }
        $names = Unique @($row.Params | ForEach-Object { $_[1] }) $csKeywords
        $signature = @()
        $pinned = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $cells = Cells $row.Params[$i]
                if ($cells -gt 0) {
                        $signature += "Any[] " + $names[$i]
                        $pinned += ,@($names[$i], $cells)
                } else {
                        $signature += $csTypes[$row.Params[$i][0]] + " " + $names[$i]
                }
        }
        $cs.Add(("        public static {0} {1}({2})" -f $csResults[$row.Result], $row.Name, ($signature -join ", ")))
        $cs.Add("        {")
        foreach ($pin in $pinned) {
                $cs.Add(("                NativeCall.Need({0}, {1}, nameof({0}));" -f $pin[0], $pin[1]))
        }
        if ($pinned.Count -gt 0) {
                $cs.Add(("                fixed (Any* {0}) {{" -f (($pinned | ForEach-Object { "{0}_at = {0}" -f $_[0] }) -join ", ")))
        }
        $vectors = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                if (VectorRef $row.Params[$i]) {
                        $vectors += $names[$i]
                        $cs.Add(("                Any* {0}_at = stackalloc Any[2];" -f $names[$i]))
                }
        }
        $cs.Add("                NativeCall call = default;")
        $taken = @()
        for ($i = 0; $i -lt $row.Params.Count; $i++) {
                $kind = $row.Params[$i][0]
                $cells = Cells $row.Params[$i]
                if ($cells -gt 0) {
                        $cs.Add(("                call.Ref({0}_at, {1});" -f $names[$i], $cells))
                } elseif (VectorRef $row.Params[$i]) {
                        $cs.Add(("                call.Ref({0}, {0}_at);" -f $names[$i]))
                } elseif ($outs.ContainsKey($kind)) {
                        $cs.Add(("                call.Out({0});" -f $names[$i]))
                        $taken += ,@($outs[$kind], $names[$i])
                } else {
                        $cs.Add(("                call.Put({0});" -f $names[$i]))
                }
        }
        $run = "call.{0}(0x{1:X16}ul)" -f $csRuns[$row.Result], $row.Hash
        if ($row.Result -eq "void") {
                $cs.Add("                $run;")
        } elseif ($taken.Count + $vectors.Count -eq 0) {
                $cs.Add("                return $run;")
        } else {
                $cs.Add(("                {0} result = {1};" -f $csResults[$row.Result], $run))
        }
        for ($slot = 0; $slot -lt $taken.Count; $slot++) {
                $cs.Add(("                {0} = call.{1}({2});" -f $taken[$slot][1], $csTakes[$taken[$slot][0]], $slot))
        }
        foreach ($name in $vectors) {
                $cs.Add(("                {0} = NativeCall.Vector({0}_at[0], {0}_at[1]);" -f $name))
        }
        if ($row.Result -ne "void" -and $taken.Count + $vectors.Count -gt 0) {
                $cs.Add("                return result;")
        }
        if ($pinned.Count -gt 0) {
                $cs.Add("                }")
        }
        $cs.Add("        }")
        $cs.Add("")
}
if ($null -ne $space) {
        if ($cs[$cs.Count - 1] -eq "") {
                $cs.RemoveAt($cs.Count - 1)
        }
        $cs.AddRange([string[]]@("}", ""))
}

$layout = New-Object System.Collections.Generic.List[string]
$sizes = New-Object System.Collections.Generic.List[string]
$layout.AddRange([string[]]@("static const struct { u64 hash; u32 cells; u32 pointers; u32 objects; u32 texts; u32 sized; u32 addresses; } module_layouts[] = {"))
foreach ($row in ($rows | Sort-Object Hash)) {
        $cell = 0
        $pointers = 0
        $objects = 0
        $texts = 0
        $sized = 0
        $addresses = 0
        foreach ($param in $row.Params) {
                if ($param[0].EndsWith("*") -or $param[0].EndsWith("&")) {
                        $pointers = $pointers -bor (1 -shl $cell)
                }
                if ($param[0] -eq "const char*") {
                        $texts = $texts -bor (1 -shl $cell)
                }
                if ($param[2] -gt 0) {
                        $sized = $sized -bor (1 -shl $cell)
                }
                if ($param[4]) {
                        $addresses = $addresses -bor (1 -shl $cell)
                }
                if ((Cells $param) -gt 0 -or (VectorRef $param)) {
                        $sizes.Add(("        {{ 0x{0:X16}ull, {1}, {2}, {3} }}," -f $row.Hash, $cell, $param[2], @{ "in" = 1; "out" = 2; "inout" = 3 }[$param[3]]))
                }
                if ($param[0] -eq "Any") {
                        $objects = $objects -bor (1 -shl $cell)
                }
                $cell += if ($param[0] -eq "Entity" -or $param[0] -eq "Vector3") { 2 } else { 1 }
        }
        $layout.Add(("        {{ 0x{0:X16}ull, {1}, 0x{2:X}u, 0x{3:X}u, 0x{4:X}u, 0x{5:X}u, 0x{6:X}u }}," -f $row.Hash, $cell, $pointers, $objects, $texts, $sized, $addresses))
}
$layout.AddRange([string[]]@("};", "", "static const struct { u64 hash; u32 cell; u32 bytes; u32 direction; } module_sizes[] = {"))
$layout.AddRange([string[]]$sizes)
if ($sizes.Count -eq 0) {
        $layout.Add("        { 0, 0, 0, 0 },")
}
$layout.AddRange([string[]]@("};", ""))

$named = New-Object System.Collections.Generic.List[object]
foreach ($space in $database.PSObject.Properties) {
        foreach ($native in $space.Value.PSObject.Properties) {
                $entry = $native.Value
                $params = "?"
                if ($null -ne $entry.params) {
                        $params = (@($entry.params | ForEach-Object { "{0}|{1}|{2}|{3}|{4}" -f $_.type, $_.name, $(if ($null -ne $_.bytes) { [int]$_.bytes } else { 0 }), $(if ($null -ne $_.direction) { @{ "in" = 1; "out" = 2; "inout" = 3 }[[string]$_.direction] } else { 0 }), $(if ($_.objects -eq $true) { 1 } else { 0 }) }) -join ",")
                }
                $result = if ($null -ne $entry.return_type) { [string]$entry.return_type } else { "?" }
                $named.Add([pscustomobject]@{ Hash = [Convert]::ToUInt64($native.Name.Substring(2), 16); Space = $space.Name; Name = [string]$entry.name; Params = $params; Result = $result })
        }
}
$names = New-Object System.Collections.Generic.List[string]
$names.Add("static const NativeNamed natives_named[] = {")
foreach ($row in ($named | Sort-Object Hash)) {
        $names.Add(("        {{ 0x{0:X16}ull, `"{1}`", `"{2}`", `"{3}`", `"{4}`" }}," -f $row.Hash, $row.Space.Replace('\', '\\').Replace('"', '\"'), $row.Name.Replace('\', '\\').Replace('"', '\"'), $row.Params.Replace('\', '\\').Replace('"', '\"'), $row.Result.Replace('\', '\\').Replace('"', '\"')))
}
$names.AddRange([string[]]@("};", ""))

$encoding = New-Object System.Text.UTF8Encoding $false
[System.IO.File]::WriteAllText((Join-Path $natives "natives.h"), ($cpp -join "`n"), $encoding)
[System.IO.File]::WriteAllText((Join-Path $natives "natives.blood"), (($blood -join "`n").TrimEnd("`n") + "`n"), $encoding)
[System.IO.File]::WriteAllText((Join-Path $natives "natives.cs"), ($cs -join "`n"), $encoding)
[System.IO.File]::WriteAllText((Join-Path $natives "natives_layout.h"), ($layout -join "`n"), $encoding)
[System.IO.File]::WriteAllText((Join-Path $natives "natives_names.h"), ($names -join "`n"), $encoding)
Write-Host ("{0} natives written to ext\natives\natives.h, natives.blood and natives.cs" -f $rows.Count)
exit 0
