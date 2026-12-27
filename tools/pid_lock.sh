acquire_pid_lock() {
    local lock=$1 owner
    if ! mkdir "$lock" 2>/dev/null; then
        owner=$(cat "$lock/pid" 2>/dev/null) || return 1
        [[ "$owner" =~ ^[1-9][0-9]*$ ]] && ! kill -0 "$owner" 2>/dev/null || return 1
        mkdir "$lock/reclaim" 2>/dev/null || return 1
        if [ "$(cat "$lock/pid" 2>/dev/null)" != "$owner" ]; then
            rmdir "$lock/reclaim"
            return 1
        fi
        echo "== recovering stale $lock (pid $owner)"
        rm -f "$lock/heavy" || return 1
        echo $$ > "$lock/pid" || return 1
        rmdir "$lock/reclaim"
    else
        echo $$ > "$lock/pid"
    fi
}

release_pid_lock() {
    [ "$(cat "$1/pid" 2>/dev/null)" = "$$" ] || return 1
    rm -f "$1/pid" "$1/heavy" && rmdir "$1"
}
