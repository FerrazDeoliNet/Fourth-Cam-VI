-- Fourth Cam VI-Muse v1.3
-- Primeira pessoa nativa como etapa do ciclo do botao de Visao (VISE/VODKA).
-- Por FerrazDeoliNet & Muse.

-- Fourth Cam VI-Muse.luau v1.3 (Muse, para FerrazDeoliNet)
-- Primeira pessoa como etapa do ciclo do botao de Visao (View/Back/Share/Touchpad).
-- Ciclo esperado: perto -> medio -> longe -> PRIMEIRA PESSOA -> perto...
-- Estrategia: quando o modo atual e o mais longe (2) e o botao e apertado,
-- o jogo ciclaria para perto; nos ligamos a primeira pessoa nativa por cima.
-- Quando ja esta em primeira pessoa e o botao e apertado, desligamos e o
-- ciclo do jogo continua normalmente.
-- F6/F7 do VODKA continuam funcionando como antes.

local function log(m)
    vise.log("Fourth Cam VI-Muse: " .. m)
end

if not vise.native.available() then
    log("natives indisponiveis, nao rodando")
    return
end

local BUTTONS = { "BACK", "VIEW", "SELECT", "SHARE", "TOUCHPAD" }
local FAR_MODE = 2
local cooldown = 0.0
local press_count = 0
local was_in_vehicle = false
local aim_forward_until = 0.0
local started = false

local function native_bool(name, sig, ...)
    local ok, v = pcall(vise.native.call, name, sig, ...)
    return ok and v == true
end

local function in_first_person()
    return native_bool("CAMERA::_IS_IN_FULL_FIRST_PERSON_MODE", "->b")
end

local function set_first_person(on)
    local ok, err = pcall(vise.native.call, "CAMERA::_SET_VIEW_MODE_FIRST_PERSON", "b->", on)
    log("set_first_person(" .. tostring(on) .. ") ok=" .. tostring(ok) .. " err=" .. tostring(err))
    return ok
end

local probed = false
local function view_mode(in_vehicle)
    local names = if in_vehicle
        then { "CAMERA::GET_FOLLOW_VEHICLE_CAM_VIEW_MODE", "CAMERA::_GET_FOLLOW_VEHICLE_CAM_VIEW_MODE" }
        else { "CAMERA::GET_FOLLOW_PED_CAM_VIEW_MODE", "CAMERA::_GET_FOLLOW_PED_CAM_VIEW_MODE" }
    for _, name in ipairs(names) do
        for _, sig in ipairs({ "->i32", "->u32", "->f32" }) do
            local ok, v = pcall(vise.native.call, name, sig)
            if not probed then
                log("probe " .. name .. " " .. sig .. " ok=" .. tostring(ok) .. " v=" .. tostring(v))
            end
            if ok and type(v) == "number" then
                probed = true
                return math.floor(v)
            end
        end
    end
    probed = true
    return nil
end

local function view_pressed()
    for _, b in ipairs(BUTTONS) do
        local ok, down = pcall(vise.input.pad_just_pressed, b)
        if ok and down == true then
            return b
        end
    end
    -- Tecla V fica com o jogo (ciclo padrao), sem interferencia do mod.
    return nil
end


local function vehicle_handle(ped)
    local ok, v = pcall(vise.native.call, "PED::GET_VEHICLE_PED_IS_USING", "h->h", ped)
    if ok and type(v) == "string" and vise.native.handle_valid(v) then
        return v
    end
    local ok2, seated = pcall(vise.native.call, "PED::IS_PED_SITTING_IN_ANY_VEHICLE", "h->b", ped)
    if ok2 and seated == true then
        return "seated"
    end
    return nil
end

local function aim_forward(ped, veh)
    -- Native real deste build (achada no photo_mode_director): reseta
    -- heading/pitch da camera de gameplay para a frente do personagem.
    local ok1 = pcall(vise.native.call, "CAMERA::_RESET_GAMEPLAY_CAM_HEADING_AND_PITCH", "->")
    local ok2 = false
    return ok1, ok2
end

vise.on_tick(function(dt)
    if not started then
        started = true
        log("pronto v1.3 - botao de Visao inclui primeira pessoa no ciclo")
    end
    if cooldown > 0 then
        cooldown = cooldown - dt
    end

    -- Entrada no veiculo em primeira pessoa: mirar para frente (volante/capo)
    -- durante a animacao, para nao virar a cabeca para tras.
    local okp2, ped2 = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if okp2 and type(ped2) == "string" and vise.native.handle_valid(ped2) then
        local veh = vehicle_handle(ped2)
        local now = vise.time.clock()
        if veh and not was_in_vehicle then
            was_in_vehicle = true
            if in_first_person() then
                aim_forward_until = now + 3.0
                local a, b = aim_forward(ped2, veh)
                log("entrou no veiculo em FP: aim_forward heading=" .. tostring(a) .. " pitch=" .. tostring(b))
            end
        elseif not veh then
            was_in_vehicle = false
        end
        if aim_forward_until > 0 and now >= aim_forward_until then
            aim_forward_until = 0
            if in_first_person() then
                local okr, rel = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_RELATIVE_HEADING", "->f32")
                local a, b = aim_forward(ped2, veh)
                log(string.format("reset pos-porta: relHdg=%s heading=%s pitch=%s",
                    if okr and type(rel) == "number" then string.format("%.0f", math.deg(rel)) else "nil",
                    tostring(a), tostring(b)))
            end
        end
    end

    local btn = view_pressed()
    if not btn or cooldown > 0 then
        return
    end

    local okp, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if not okp or type(ped) ~= "string" or not vise.native.handle_valid(ped) then
        return
    end
    if not native_bool("CAMERA::IS_GAMEPLAY_CAM_RENDERING", "->b") then
        return
    end

    local in_vehicle = native_bool("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false)
    local mode = view_mode(in_vehicle)
    local fp = in_first_person()
    log("press " .. btn .. " vehicle=" .. tostring(in_vehicle) .. " mode=" .. tostring(mode) .. " fp=" .. tostring(fp))

    if fp then
        set_first_person(false)
        press_count = 0
        cooldown = 0.35
    elseif mode == FAR_MODE then
        set_first_person(true)
        press_count = 0
        cooldown = 0.35
    elseif mode == nil then
        press_count = press_count + 1
        log("fallback contagem " .. press_count .. "/3")
        if press_count >= 3 then
            set_first_person(true)
            press_count = 0
            cooldown = 0.35
        end
    end
end)

-- FOV dinamico: so em veiculo + primeira pessoa.
-- Base 90 graus horizontais; abre com a aceleracao (cabeca jogada pra tras),
-- fecha de leve na frenagem, teto 110 acima de 250 km/h. Suave, sem degrau.
local dyn_timer = 0
local dyn_prev_mps = nil
local dyn_smooth = 90
vise.on_tick(function(dt)
    dyn_timer = dyn_timer + dt
    if dyn_timer < 0.25 then return end
    local step = dyn_timer
    dyn_timer = 0
    local okp, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if not okp then return end
    local okf, fp = pcall(vise.native.call, "CAMERA::_IS_IN_FULL_FIRST_PERSON_MODE", "->b")
    local okv, veh = pcall(vise.native.call, "PED::GET_VEHICLE_PED_IS_USING", "h->h", ped)
    if okf and fp == true and okv and type(veh) == "string" and vise.native.handle_valid(veh) then
        local oks, mps = pcall(vise.native.call, "ENTITY::GET_ENTITY_SPEED", "h->f32", veh)
        if not oks then return end
        local kmh = mps * 3.6
        local accel = 0
        if dyn_prev_mps then accel = (mps - dyn_prev_mps) / step end
        dyn_prev_mps = mps
        local speed_part = 12 * math.min(kmh / 250, 1)
        local accel_part = math.max(-4, math.min(8, accel * 1.6))
        local target = math.max(86, math.min(110, 90 + speed_part + accel_part))
        dyn_smooth = dyn_smooth + (target - dyn_smooth) * 0.35
        log(string.format("dynfov kmh=%.0f accel=%.1f target=%.1f", kmh, accel, dyn_smooth))
    else
        dyn_prev_mps = nil
        dyn_smooth = 90
    end
end)
