using namespace System.Collections.Generic

$PSStyle.OutputRendering = 'ANSI'

[string] $cStandard = "clatest"
[string] $cCompiler = "clang-cl.exe"
[string] $cLinker = "clang-cl.exe"
[string] $cTarget = "pbuild"

[string] $mimallocLib = "$env:VCPKG_ROOT\installed\x64-windows-static\lib"
[string] $cIncludes = "/Iinclude"
[string] $cOptimization = "/Gy /fp:fast /clang:-O3 /clang:-march=native"
[string] $cWinVer = "/D_WIN32_WINNT=0x0A00"
[string] $cAvoidTrouble = "/clang:-Wno-keyword-macro"
#[string]$cDebug = "-fsanitize=address /O0"

[string]$cStrictFlags = @(
    "/clang:-Wall /clang:-Wextra /clang:-Wpedantic /clang:-Werror /clang:-Wuninitialized /clang:-Wold-style-definition "
    "/clang:-Wsign-conversion /clang:-Wcast-align /clang:-Wcast-qual /clang:-Wstrict-aliasing=2 /clang:-Wpointer-arith /clang:-Warray-bounds "
    "/clang:-Wnull-dereference /clang:-Wmissing-prototypes /clang:-Wstrict-prototypes /clang:-Wconversion /clang:-Wredundant-decls /clang:-Wvla "
    "/clang:-Wshadow /clang:-Wundef /clang:-Wformat=2 /clang:-Wformat-security /clang:-Wwrite-strings /clang:-Wdouble-promotion /clang:-Wfloat-equal "
    "/clang:-Wswitch-enum /clang:-Wswitch-default /clang:-Wunused /clang:-Wunused-function /clang:-Wunused-variable /clang:-Wunused-parameter "
    "/clang:-Wno-padded /clang:-Wno-declaration-after-statement /clang:-Weverything /clang:-Wno-unsafe-buffer-usage /clang:-Wno-disabled-macro-expansion "
    "/clang:-Wno-c++-keyword /clang:-Wno-unused-macros"
) -join ""

[string] $cCflags = "/nologo /std:$cStandard -fcolor-diagnostics -fansi-escape-codes /MT $cOptimization $cIncludes $cStrictFlags $cAvoidTrouble $cWinVer"
[string] $cLdflags = "/nologo /link /LIBPATH:$mimallocLib advapi32.lib mimalloc.lib /SUBSYSTEM:CONSOLE"
[string] $ccJson = "compile_commands.json"

[string] $cCwd = $PWD.Path
[string] $cSrc = Join-Path $cCwd "src"

[System.IO.DirectoryInfo] $cBuild = [System.IO.Path]::Combine($cCwd, "build")
if (-not $cBuild.Exists) { New-Item -ItemType Directory -Path $cBuild | Out-Null }

class ObjectFile {
    [string] $fullPath
    [string] $fileName

    ObjectFile([string] $fPath, [string] $fName) {
        $this.fullPath = $fPath
        $this.fileName = $fName
    }
}


[List[ObjectFile]] $objFileList = [List[ObjectFile]]::new()

function Compile {
    param (
        [Parameter(Mandatory)]
        [int]$LogLevel
    )
    
    [List[PSCustomObject]] $compileDb = [List[PSCustomObject]]::new()
    [string[]] $baseArgs = ($cCflags -split '\s+')
    if (-not (([System.IO.DirectoryInfo]$ccJson).Exists)) { Write-Output "" > $ccJson }

    Get-ChildItem -Path $cSrc -Filter "*.c" -Exclude "*_posix.c" -Recurse -File | ForEach-Object {
        [string] $relativePath = [System.IO.Path]::GetRelativePath($cSrc, $_.FullName)

        [string] $objName = ($relativePath -replace '[\\/]', '_') -replace '\.c$', '.obj'
        [string] $objPath = [System.IO.Path]::Combine($cBuild, $objName)
        [string] $srcFileFullPath = $_.FullName

        [string[]] $extraArgs = @("/clang:-DLOG_LEVEL=$LogLevel", "/c", "$srcFileFullPath", "/Fo:$objPath")
        [string[]] $cArgs = $baseArgs + $extraArgs

        [PSCustomObject] $dbEntry = [ordered]@{ 
            arguments = @($cCompiler) + ($cArgs | ForEach-Object { $_ -replace '\\', '/' }) 
            directory = $cCwd -replace '\\', '/' 
            file      = $srcFileFullPath -replace '\\', '/' 
            output    = $objPath -replace '\\', '/'
        }
        
        $compileDb.Add($dbEntry)
        
        [string]$relPathNorm = $relativePath -replace '\\', '/'
        Write-Host "src/$relPathNorm => build/$objName"
        $objFileList.Add([ObjectFile]::new($objPath, $objName))

        #Write-Host "ARGS: $($cArgs -join ' | ')"
        $outString = (& $cCompiler $cArgs 2>&1) -join [System.Environment]::NewLine
        [int] $exitCode = $LASTEXITCODE

        if (-not ($exitCode -eq 0)) { 
            Write-Host "$outString" 
            Break
        }
    }

    # 4. Safe JSON Serialization Check
    if ($compileDb.Count -gt 0) {
        # Explicitly pass the ToArray() array to prevent pipeline unrolling bugs
        [string] $jsonContent = $compileDb.ToArray() | ConvertTo-Json -Depth 10
        Set-Content -Path $ccJson -Value $jsonContent -Encoding UTF8
    }
    else {
        Set-Content -Path $ccJson -Value "[]" -Encoding UTF8
    }

    $LASTEXITCODE = 0
}

function LinkObjs {
    param ()
    
    if (-not ($objFileList.Count -eq 0)) {
        [string[]] $objPaths = foreach ($obj in $objFileList) { $obj.fullPath }
        [string[]] $linkArgs = $objPaths + "/Fe:$cTarget.exe" + ($cLdflags -split '\s+')

        [string] $outString = (& $cLinker $linkArgs 2>&1) -join [System.Environment]::NewLine
        [int] $exitCode = $LASTEXITCODE

        if (-not ($exitCode -eq 0)) {
            Write-Host "Failed to link final executable: $outString"
            Return
        }
    }
}

[int] $logLvl = if ($args.Count -gt 0) { $args[0] } else { 1 }
#[string] $linkerMode = if ($args.Count -gt 1) { $args[1] } else { "static" }

Compile($logLvl)
LinkObjs