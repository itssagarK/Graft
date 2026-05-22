package main

import (
	"fmt"
	"os"

	"github.com/spf13/cobra"
)

var rootCmd = &cobra.Command{
	Use:   "graft",
	Short: "Graft CLI - The Lightweight Desktop Framework",
	Long:  `A fast, zero-dependency CLI for building and packaging Graft applications.`,
}

var buildCmd = &cobra.Command{
	Use:   "build",
	Short: "Builds the application",
	Run: func(cmd *cobra.Command, args []string) {
		fmt.Println("Building Graft application...")
		// Build logic here
	},
}

var packageCmd = &cobra.Command{
	Use:   "package",
	Short: "Packages the application into MSI/DMG/DEB",
	Run: func(cmd *cobra.Command, args []string) {
		fmt.Println("Packaging Graft application...")
		// Installer generation logic here
	},
}

var signCmd = &cobra.Command{
	Use:   "sign",
	Short: "Signs the application binary (EV on Windows, Notarization on macOS)",
	Run: func(cmd *cobra.Command, args []string) {
		fmt.Println("Signing application...")
		// Code signing integration here
	},
}

var versionCmd = &cobra.Command{
	Use:   "version",
	Short: "Print the CLI version",
	Run: func(cmd *cobra.Command, args []string) {
		fmt.Println("Graft CLI v1.0.0 (Go Edition)")
	},
}

func init() {
	rootCmd.AddCommand(buildCmd)
	rootCmd.AddCommand(packageCmd)
	rootCmd.AddCommand(signCmd)
	rootCmd.AddCommand(versionCmd)
}

func main() {
	if err := rootCmd.Execute(); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
