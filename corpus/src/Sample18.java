public class Sample18 {
    private final int value = 18;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample18().add(1));
    }
}
