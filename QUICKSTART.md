# Quick Start Guide

## Installation & Running

### Prerequisites
- Linux system with /proc filesystem
- GCC compiler
- POSIX threading support

### Building

```bash
# Clone or navigate to project directory
cd linux-system-monitor

# Build the project
make

# Or build with optimizations
make release
```

### Running

```bash
# Run the monitor
./system-monitor

# With elevated privileges (optional, for full process visibility)
sudo ./system-monitor

# Run and save output
./system-monitor > monitor.log 2>&1 &
```

### Exit

Press `Ctrl+C` to gracefully shutdown all threads.

## First Run

1. **Compile**
   ```bash
   make
   ```

2. **Execute**
   ```bash
   ./system-monitor
   ```

3. **Observe**
   - System metrics update every 2 seconds
   - Press Ctrl+C when done

## Output Explanation

```
╔════════════════════════════════════════════════════════════════╗
║          Linux System Monitor - Real-time Metrics             ║
╚════════════════════════════════════════════════════════════════╝

┌─ CPU ──────────────────────────────────────────────────────────┐
│ Usage: 12.5%                          ← CPU utilization
│ User:  1000  | Nice:  50  | System: 500  | Idle: 8500
│ ↑ CPU ticks: User, Nice priority, Kernel, Idle
└────────────────────────────────────────────────────────────────┘

┌─ Memory ───────────────────────────────────────────────────────┐
│ Total:     15.50 GB                   ← Total RAM
│ Available: 8.25 GB                    ← Readily usable RAM
│ Used:      7.25 GB (46.8%)            ← Active + Cached
│ Cached:    3.50 GB                    ← File system cache
└────────────────────────────────────────────────────────────────┘

┌─ Top Processes by Memory ──────────────────────────────────────┐
│ PID     | Name                 | Memory      | State
│ ↓       │ ↓                    │ ↓           │ ↓
│ Process │ Command name         │ Memory used │ S/R/D
├─────────┼──────────────────────┼─────────────┼───────┤
│    1024 | chrome               | 512.30 MB   | S
│     856 | firefox              | 384.50 MB   | S
│    2048 | code                 | 256.75 MB   | S
└────────────────────────────────────────────────────────────────┘

Last update: Thu Jan  1 12:34:56 2026
Press Ctrl+C to exit.
```

### CPU Section
- **Usage**: Percentage of CPU actively working
- **Ticks**: Absolute counts from /proc/stat
  - User: Time in user-space processes
  - Nice: Time in niced processes
  - System: Time in kernel code
  - Idle: Unused CPU time

### Memory Section
- **Total**: Maximum usable memory
- **Available**: Can be allocated immediately
- **Used**: Active + Cached memory
- **Cached**: File system cache (recoverable)

### Process Section
- **PID**: Process ID
- **Name**: Command name (from /proc/[pid]/stat)
- **Memory**: Resident Set Size (RSS) in KB
- **State**: Process state (S=Sleep, R=Running, D=Disk, Z=Zombie)

## Common Tasks

### Monitor Specific Application
```bash
./system-monitor | grep -E "firefox|chrome|python"
```

### Save Metrics to File
```bash
./system-monitor > metrics_`date +%s`.log 2>&1 &
```

### Monitor Specific Duration
```bash
timeout 300 ./system-monitor
# Monitor for 5 minutes (300 seconds)
```

### Check Memory Leaks
```bash
valgrind ./system-monitor
# Press Ctrl+C after a few seconds
# Check "Heap summary" at exit
```

### Monitor Thread Performance
```bash
while true; do
    echo "Thread count:"
    ps -o nlwp -p $(pgrep system-monitor)
    sleep 5
done
```

## Configuration

### Adjust Refresh Rate
Edit `common.h`:
```c
#define REFRESH_INTERVAL 2  /* Change to 1, 3, 5, etc. */
```
Then rebuild:
```bash
make clean && make
```

### Track More Processes
Edit `common.h`:
```c
#define MAX_PROCESSES 512  /* Increase from 256 */
```
Then rebuild:
```bash
make clean && make
```

## Troubleshooting

### "Failed to open /proc/stat"
**Problem**: /proc filesystem not available
**Solution**: Run on Linux system with /proc filesystem

### "High CPU usage"
**Problem**: Monitor consuming too much CPU
**Solution**: 
1. Increase REFRESH_INTERVAL to 3-5 seconds
2. Reduce MAX_PROCESSES
3. Rebuild: `make clean && make release`

### "No output appearing"
**Problem**: Display not updating
**Solution**:
1. Check terminal supports ANSI codes
2. Make sure not piping to pager
3. Run directly: `./system-monitor`

### "Cannot create thread"
**Problem**: Thread creation failed
**Solution**:
1. Check system resource limits: `ulimit -a`
2. Close other applications
3. Check for memory leaks

## Performance Tips

### For Slow Systems
```bash
# Edit Makefile, compile with -O3 optimization
make release

# Increase refresh interval
vim common.h  # Change REFRESH_INTERVAL to 3-5
make clean && make
```

### For Systems with Many Processes
```bash
# Increase MAX_PROCESSES in common.h
# Default 256 may be insufficient if you have:
# - Thousands of processes
# - Running containers
# - Many multi-threaded apps
```

### For 24/7 Monitoring
```bash
# Check for memory leaks periodically:
valgrind --leak-check=summary ./system-monitor &
sleep 3600
kill %1

# Or run with tee for logging:
./system-monitor | tee -a /var/log/system-monitor.log
```

## Next Steps

### Understand the Code
1. Read [README.md](README.md) for architecture overview
2. Review [IMPLEMENTATION_GUIDE.md](IMPLEMENTATION_GUIDE.md) for detailed design
3. Examine source files with inline documentation

### Extend the Monitor
- Add disk I/O monitoring
- Track network interface stats
- Monitor temperature sensors
- Export to CSV or JSON

### Deploy in Production
1. Build release version: `make release`
2. Test thoroughly on target system
3. Monitor for 24+ hours for stability
4. Set up log rotation for output
5. Create systemd service if desired

## Command Reference

| Command | Purpose |
|---------|---------|
| `make` | Build project |
| `make release` | Build optimized |
| `make debug` | Build with symbols |
| `make clean` | Remove build files |
| `make install` | Install system-wide |
| `make help` | Show build options |
| `./system-monitor` | Run monitor |
| `./system-monitor > log.txt` | Save output |
| `Ctrl+C` | Stop monitor |

## Performance Metrics

Typical system usage:
- **CPU**: < 1% on idle system
- **Memory**: 2-5 MB
- **Threads**: 4 (plus main)
- **File Descriptors**: 10-20

## Getting Help

1. Check error messages - they're descriptive
2. Review [IMPLEMENTATION_GUIDE.md](IMPLEMENTATION_GUIDE.md)
3. Check [CONFIGURATION.md](CONFIGURATION.md) for tuning
4. Review source code comments
5. Use `valgrind` for debugging

## Example Workflows

### Monitor System Health
```bash
./system-monitor &
# Let it run for a while
# Observe trends in CPU and memory
```

### Find Memory Hogs
```bash
./system-monitor
# Look at "Top Processes by Memory" section
# Identify processes consuming most RAM
```

### Debug Performance Issues
```bash
valgrind --tool=helgrind ./system-monitor
# Check for race conditions
# Look for synchronization issues
```

### Long-term Monitoring
```bash
nohup ./system-monitor > monitor_$(date +%Y%m%d).log 2>&1 &
# Monitor runs in background
# Output saved to dated file
# Survives logout
```

## License

This project is provided as-is for educational and production use.

---

**Ready to start?** Run `make` and then `./system-monitor`!
