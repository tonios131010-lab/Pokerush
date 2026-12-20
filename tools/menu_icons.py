"""Pictogrammes de navigation en pixels natifs, indépendants du catalogue d'objets."""
COLORS = ("000000", "182944", "ffffff", "abbfd0", "52698b", "ed4945", "a92846",
          "ffcb38", "d88022", "fff49c", "4ccbf3", "2777be", "4bd998", "118879",
          "ac73ee", "6436a0")


def icons():
    out = {}
    def start(name):
        nonlocal grid
        grid = [[0]*22 for _ in range(22)]
        out[name] = grid
    def box(x,y,w,h,c):
        assert 0<=x and 0<=y and x+w<=22 and y+h<=22
        for line in grid[y:y+h]:
            line[x:x+w] = [c]*w
    def panel(x,y,w,h,c):
        box(x+1,y,w-2,h,1)
        box(x,y+1,w,h-2,1)
        box(x+1,y+1,w-2,h-2,c)
    def disk(cx,cy,r,c):
        for y in range(-r,r+1):
            for x in range(-r,r+1):
                if x*x+y*y <= r*r+r//2:
                    grid[cy+y][cx+x]=c
    def arrow(y,right,color):
        for d in range(-5,6):
            w = 6-abs(d)
            x = 14 if right else 8-w
            box(x,y+d,w,1,1)
            if w>2:
                box(x+1,y+d,w-2,1,color)
        box(2 if right else 7,y-2,13,5,1)
        box(3 if right else 6,y-1,13,3,color)
    grid = []
    start("REORDER")
    arrow(5,True,10)
    arrow(16,False,5)

    start("BAG")
    panel(7,0,8,7,8)
    box(9,2,4,2,0)
    panel(1,9,20,11,6)
    panel(3,4,16,18,8)
    panel(3,3,16,9,7)
    box(5,4,11,1,9)
    panel(5,13,12,7,5)
    box(6,14,10,1,2)
    panel(9,9,4,5,3)

    start("TRAIN")
    panel(0,8,22,6,3)
    box(1,9,20,1,2)
    for x in (4,13):
        panel(x,3,5,16,11)
        box(x+1,5,3,3,10)
        box(x+1,14,3,3,4)
    for x in (1,17):
        panel(x,6,4,10,4)
        box(x+1,7,2,2,3)

    start("DEX")
    panel(3,1,16,20,6)
    box(5,17,13,3,2)
    box(5,19,12,1,3)
    panel(3,1,16,17,5)
    box(5,2,1,14,6)
    box(7,2,10,1,2)
    disk(12,9,5,1)
    disk(12,9,4,2)
    box(8,8,9,2,1)
    disk(12,9,2,1)
    disk(12,9,1,2)
    box(12,16,3,5,11)

    start("TROPHY")
    panel(0,4,22,8,7)
    box(2,6,18,4,1)
    box(3,7,16,2,0)
    panel(8,11,6,8,8)
    for y,w in enumerate([14,14,14,14,14,14,14,12,12,10,8,6]):
        box(11-w//2,2+y,w,1,1)
        if y and y<11:
            box(12-w//2,2+y,w-2,1,8)
            box(12-w//2,2+y,w-4,1,7)
    box(5,3,12,1,9)
    box(6,5,2,4,9)
    box(10,14,1,3,7)
    panel(4,17,14,5,4)
    box(8,18,6,2,7)

    start("SETTINGS")
    for y in range(21):
        for x in range(21):
            a,b=sorted((abs(x-10),abs(y-10)))
            if (a<=2 and b<=10) or (b-a<=3 and a+b<=15) or a*a+b*b<=54:
                grid[y][x]=1
    teeth=[r[:] for r in grid]
    for y in range(1,20):
        for x in range(1,20):
            if all(teeth[y+j][x+i] for i,j in [(0,0),(-1,0),(1,0),(0,1),(0,-1)]):
                grid[y][x]=3 if y<11 else 4
    disk(10,10,6,3)
    disk(10,10,5,4)
    disk(10,10,4,1)
    disk(10,10,3,2)

    start("WALLET")
    panel(1,3,18,11,8)
    panel(3,2,16,9,2)
    panel(1,6,19,14,8)
    box(3,7,15,2,7)
    panel(12,10,10,6,6)
    box(14,12,2,2,9)

    start("SHOP")
    panel(3,6,16,15,3)
    panel(5,11,6,10,11)
    panel(12,11,6,7,10)
    box(13,12,3,2,2)
    for y in range(6):
        x=4-y//2
        box(x-1,y+1,24-2*x,1,1)
        if y:
            for j in range(x,22-x):
                grid[y+1][j]=5 if (j-x)*5//(22-2*x)%2==0 else 2
    for i in range(5):
        panel(1+4*i,6,4,4,6 if i%2==0 else 3)
        box(2+4*i,6,2,2,5 if i%2==0 else 2)

    start("MEGA")
    for r,c in [(10,1),(9,15),(8,14),(7,15)]:
        disk(10,10,r,c)
    for i,w in enumerate((1,2,3,4,3,2,1)):
        box(5,7+i,2,1,2)
        box(14,7+i,2,1,2)
        if i<4:
            box(6+w,7+i,2,1,2)
            box(13-w,7+i,2,1,2)
    box(6,3,4,1,2)

    start("STATS")
    for i,h in enumerate((7,12,18)):
        x=2+i*6
        panel(x,20-h,6,h,(12,10,7)[i])
        box(x+1,21-h,1,h-3,2)
    box(1,19,20,2,1)

    start("MOVES")
    for y,row in enumerate([
        "       #######", "      #+++++#", "      #+**++#", "     #+**++#",
        "    #+**++#", "    #+*+++#", "   #+++++#", "  #+++++########",
        "  #+++++++++++#", " #+++++++++++#", "#+++++++++++#", "######+++++#",
        "     #++++#", "    #++++#", "    #+++#", "   #+++#", "   #++#",
        "  #++#", "  #+#", " ###", " #"]):
        for x,v in enumerate(row):
            grid[y][x+3]={" ":0,"#":1,"+":7 if y<11 else 8,"*":9}[v]

    start("NATURE")
    for x in (6,15):
        disk(x,7,5,1)
        disk(x,7,4,5)
    for i in range(12):
        box(i,8+i,22-2*i,1,1)
        if i<10:
            box(i+1,8+i,20-2*i,1,5 if i<7 else 6)
    box(4,5,3,2,2)
    box(3,7,2,2,2)

    start("ABILITY")
    for y,w in enumerate((2,4,4,6,6,8,20,20,18,16,14,12,12,14,14,16,16,16,6)):
        box(11-w//2,y+1,w,1,1)
        if y and w>=4 and y<18:
            box(12-w//2,y+1,w-2,1,14)
    for y in range(5):
        box(10-y,15+y,2+y*2,1,1)
        box(10-y,16+y,2+y*2,1,0)
    box(10,8,2,6,2)
    box(8,10,6,2,2)

    for name,right,c in [("GIVE",True,12),("TAKE",False,10)]:
        start(name)
        arrow(6,right,c)
        panel(4,12,14,10,8)
        box(5,13,12,3,7)
        box(10,13,2,8,9)
    start("DISCARD")
    panel(4,5,14,16,4)
    box(5,6,12,12,3)
    for x in (7,10,13):
        box(x,9,2,8,4)
    panel(7,1,8,5,3)
    panel(2,4,18,4,5)
    box(4,5,14,1,2)
    return out
