package main

/*Язык надо назвать гойланг*/
import "C"

import (
	"encoding/json"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"

	"github.com/chai2010/gettext-go" /*я думал это какой-то школьник, ну типо никнейм чай2010, а нет это китаец*/
)

type ForeignTarget struct {
	Binary  string `json:"binary"`
	Command string `json:"command"`
}

type Package struct {
	Name          string         `json:"name"`
	Lang          string         `json:"lang"`
	Fetch         bool           `json:"fetch"`
	Compile       bool           `json:"compile"`
	SourceDir     string         `json:"source_dir"`
	Repo          string         `json:"repo"`
	Tag           string         `json:"tag"`
	ForeignTarget *ForeignTarget `json:"foreign_target,omitempty"`
}

type BuildConfig struct {
	Resolve []Package `json:"resolve"`
}

//export RunResolver
func RunResolver() C.int {
	gettext.SetLanguage("ru")
	gettext.BindLocale(gettext.New("rusm", "./locale"))

	_print := func(format string, args ...interface{}) {
		fmt.Printf(gettext.Gettext(format), args...)
	}

	cwd, err := os.Getwd()

	if err != nil {
		_print("Rusm \033[31mError\033[0m of CWD get: %v\n", err)
		return 1
	}
	/*гойланг*/
	buffer, err := os.ReadFile(filepath.Join(cwd, "resolved/dependency.json"))
	if err != nil {
		_print("Rusm \033[31mError\033[0m of file read: %v\n", err)
		return 1
	}

	var config BuildConfig
	if err := json.Unmarshal(buffer, &config); err != nil {
		_print("Rusm \033[31mError\033[0m of JSON parse: %v\n", err)
		return 1
	}

	cacheDir := filepath.Join(cwd, ".rusm_cache")
	resolvedDir := filepath.Join(cwd, "resolved")
	_ = os.MkdirAll(cacheDir, 0755)

	for _, pkg := range config.Resolve {
		pkgCachePath := filepath.Join(cacheDir, pkg.Name)

		if pkg.Fetch {
			if _, err := os.Stat(pkgCachePath); os.IsNotExist(err) {
				_print("\033[32mInfo\033[0m: Fetching repository %s...\n", pkg.Repo)

				cmd := exec.Command("git", "clone", "--branch", pkg.Tag, pkg.Repo, pkgCachePath)
				cmd.Stdout = os.Stdout
				cmd.Stderr = os.Stderr
				if err := cmd.Run(); err != nil {
					_print("Rusm \033[31mError\033[0m of package fetching %s: %v\n", pkg.Name, err)
					continue
				}
			} else {
				_print("\033[33mWarning\033[0m Package '%s' already exists in cache, skipping. \n", pkg.Name)
			}
		}

		/*Ладно Go не такое уж и говно, но всё равно писать я на нём не буду,
		а файл навайбкожен с Gemini из Zig-кода(пасаси эндрю келли), я заебался с этой хуйнёй,
		просто такое чувство что разработчикам зигхайля нехуй делать и они переписывают что угодно,
		суки блять, вот когда будет stable 1.0 версия тогда и поговорим, а пока
		пользуйтесь :-)*/
		finalSourceDir := strings.ReplaceAll(pkg.SourceDir, "RESOLVED_DIR", resolvedDir)

		if pkg.Compile {
			_print("\033[32mInfo\033[0m: Compiling package %s...\n", pkg.Name)

			switch strings.ToLower(pkg.Lang) {
			case "c", "c++", "C", "C++", "Си", "Си++", "Залупа":
				compiler := "gcc"
				if _, err := exec.LookPath("gcc"); err != nil {
					compiler = "clang"
				} else {
					_print("Rusm \033[31mError\033[0m: Not found C/C++ compiler\n")
					continue
				}
				_print("Using compiler: %s\n", compiler)
				_ = compiler

			case "python", "py", "python3", "удав":
				pythonBin := "python3"
				if _, err := exec.LookPath(pythonBin); err != nil {
					_print("Rusm \033[31mError\033[0m: Not found python interpreter\n")
					continue
				}
				_print("Using python: %s", pythonBin)

			case "foreign", "custom_target":
				if pkg.ForeignTarget == nil {
					_print("Rusm \033[31mError\033[0m: not specified block foreign_target for foreign field!\n")
					continue
				}

				if _, err := exec.LookPath(pkg.ForeignTarget.Binary); err != nil {
					_print("Rusm \033[31mError\033[0m: target binary '%s' not found in PATH\n", pkg.ForeignTarget.Binary)
					continue
				}

				fullCommand := pkg.ForeignTarget.Command
				fullCommand = strings.ReplaceAll(fullCommand, "SOURCE_DIR", finalSourceDir)

				_print("\033[32mInfo\033[0m: Starting custom binary '%s'\n", pkg.ForeignTarget.Binary)

				cmdArgs := strings.Fields(fullCommand)
				cmd := exec.Command(pkg.ForeignTarget.Binary, cmdArgs...)
				cmd.Stdout = os.Stdout
				cmd.Stderr = os.Stderr
				cmd.Dir = pkgCachePath

				if err := cmd.Run(); err != nil {
					_print("Rusm \033[31mError\033[0m: Failed custom build for %s: %v\n", pkg.Name, err)
					continue
				}
			/*единственная причина по которой я не перейду на Go это то что эти говноеды из гугл запретили писать в стиле allman-а,
			нет ну формально они ничего не запрещали, просто компилятор пошлёт тебя нахуй, ибо чувачки захотели подушить удава, и убрали скобки(которые тут есть),
			самое идиотское решение*/
			default:
				_print("\033[33mWarning\033[0m: Unknown target '%s'\n", pkg.Lang)
			}
		}
	}
	/*а точно, ещё эти блядские := из ебучего паскаля, ух сука, ненавижу паскаль всей душою,
	ну вот кто блять додумался добавить этот пенис ':=', и да я скорее злой сишник который критикует всё,
	но elixir мне зашел, неплохой язык, да и php, а вот C++ идёт нахуй, и возможно идея страуструпа была хорошая,
	но что сделали из языка сейчас это кошмар, про него вообще надо забыть, пишите на Rust, он в разы лучше плюсов, а лучше на Си!*/
	return 0
}

func main() {

}
